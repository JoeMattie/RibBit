#include "synth/mix/EffectRack.h"

#include "synth/mix/Headroom.h"
#include "synth/mix/ShortFade.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <variant>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr int step = 6000;
constexpr Delay oneStep{.left = EchoSteps{1}, .right = EchoSteps{1}, .repeats = Repeats{0}, .volume = Volume{100}};

/// A rack that gets a steady sound from every track, as loud as the number of the track.
struct RackRig {
    RackRig()
    {
        song.effects.fill(NoEffect{});
        song.effects[0] = oneStep;
        ends.prepare(shortFadeFrames(sampleRate));
    }

    /// The end is heard with the next blocks.
    void end() { rack.end(ends.roomForAnother()); }
    void leaveSong() { rack.leaveSong(ends.roomForAnother(), 1); }

    /// What comes back on the left side.
    std::vector<float> play(int frames, bool isSounding = true)
    {
        std::vector<float> left;
        for (int done = 0; done < frames; done += blockFrames)
            playBlock(left, rackOf(song), blockFrames, isSounding);
        return left;
    }

    /// Appends the left side of one block.
    void playBlock(std::vector<float>& left, const HeardRack& wanted, int frames, bool isSounding = true)
    {
        const TrackBlocks tracks = buffers.blocks(frames);
        for (std::size_t track = 0; track < tracks.size(); ++track) {
            const float level = isSounding ? static_cast<float>(track + 1) : 0.0f;
            std::ranges::fill(tracks[track].left, level);
            std::ranges::fill(tracks[track].right, shareOfRight * level);
        }
        std::vector<float> outLeft(tracks[0].left.size());
        std::vector<float> outRight(outLeft.size());
        rack.addTo({outLeft, outRight},
            tracks,
            wanted,
            step,
            {.reverbs = screen, .delays = delays, .sends = sends});
        ends.addTo({outLeft, outRight});
        for (const auto& side : {outLeft, outRight})
            for (const float sample : side)
                loudest = std::max(loudest, std::abs(sample));
        left.insert(left.end(), outLeft.begin(), outLeft.end());
    }

    Delay& delay() { return std::get<Delay>(song.effects[0]); }

    /// Once everything has arrived.
    float level() { return play(4 * step).back(); }

    static constexpr int blockFrames = 100;
    Song song;
    EffectRack rack{sampleRate, blockFrames};
    Leftovers ends;
    TrackBuffers buffers{blockFrames};
    WatchedPlaces* screen = nullptr;
    WatchedSends* sends = nullptr;
    WatchedDelays* delays = nullptr;
    float shareOfRight = 1; ///< Of how loud each track is on the left side.
    float loudest = 0; ///< On both sides, of all that came back.
};

bool isAllZero(const std::vector<float>& sound)
{
    return std::ranges::all_of(sound, [](float sample) { return sample == 0.0f; });
}

float steepest(const std::vector<float>& sound)
{
    float most = 0;
    for (std::size_t frame = 1; frame < sound.size(); ++frame)
        most = std::max(most, std::abs(sound[frame] - sound[frame - 1]));
    return most;
}

/// Behind another effect, a compressor that lets go slowly. It has just squashed a loud sound of track 1. The other
/// effect is on the same track, or on another one that does not go through the compressor.
struct SlowCompressor {
    explicit SlowCompressor(const Effect& before, std::size_t trackOfOther = 0) : other(trackOfOther)
    {
        song.effects.fill(NoEffect{});
        song.effects[0] = before;
        song.effects[1] = Compressor{.threshold = CompressorThreshold{-36}, .release = CompressorRelease{2000}};
        song.tracks[other].sends[0] = song.tracks[0].sends[1] = Volume{100};
        for (int block = 0; block < 100; ++block)
            play(0.3f);
        play(0);
    }

    /// What is left of one block of track 1.
    std::vector<float> play(float level, WatchedPlaces* screen = nullptr) { return playIn(rack, level, screen); }

    std::vector<float> playIn(EffectRack& played, float level, WatchedPlaces* screen = nullptr)
    {
        const TrackBlocks tracks = buffers.blocks(RackRig::blockFrames);
        const TrackBlocks earlier = earlierBuffers.blocks(RackRig::blockFrames);
        for (std::size_t track = 0; track < tracks.size(); ++track) {
            tracks[track].clear();
            earlier[track].clear();
        }
        std::ranges::fill(tracks[0].left, level);
        std::ranges::fill(tracks[other].left, level);
        const HeardRack wanted = rackOf(song);
        played.filter(tracks, earlier, wanted, std::nullopt, step, {.compressors = screen});
        std::vector<float> left(tracks[0].left.begin(), tracks[0].left.end());
        std::vector<float> outLeft(left.size());
        std::vector<float> outRight(left.size());
        played.addTo({outLeft, outRight}, tracks, wanted, step);
        return left;
    }

    /// Whether it squashes what comes next just as a new one does.
    bool isLikeNew()
    {
        EffectRack fresh(sampleRate, RackRig::blockFrames);
        for (int block = 0; block < 3; ++block)
            if (play(0.1f) != playIn(fresh, 0.1f))
                return false;
        return true;
    }

    std::size_t other;
    Song song;
    EffectRack rack{sampleRate, RackRig::blockFrames};
    TrackBuffers buffers{RackRig::blockFrames};
    TrackBuffers earlierBuffers{RackRig::blockFrames};
};

/// One of each kind. All change a low tone a lot.
std::vector<Effect> allThatTracksGoThrough()
{
    Eq eq;
    eq.bands[1] = {.frequency = EqFrequency{100}, .gain = EqGain{EqGain::highest}};
    return {TrackFilter{.cutoff = Cutoff{200}}, eq,
        Compressor{.threshold = CompressorThreshold{-36},
            .release = CompressorRelease{CompressorRelease::lowest},
            .gain = CompressorGain{CompressorGain::highest}},
        Gate{.threshold = GateThreshold{GateThreshold::highest},
            .hold = GateHold{GateHold::lowest},
            .release = GateRelease{GateRelease::lowest}},
        Tremolo{.sync = false, .speed = TremoloSpeed{TremoloSpeed::highest}, .depth = TremoloDepth{100}},
        TubeDrive{.drive = TubeDriveAmount{100}}, Amp{.gain = AmpGain{100}}, Fuzz{.drive = FuzzDrive{100}},
        Crusher{.bits = CrusherBits{1}, .rate = CrusherRate{1000}}};
}

} // namespace

TEST_CASE("nothing comes back until a track sends something")
{
    RackRig rack;
    CHECK(isAllZero(rack.play(4 * step)));
    CHECK(rack.rack.isSilent());
    rack.song.tracks[4].sends[3] = Volume{100}; // Nothing stands there.
    CHECK(isAllZero(rack.play(4 * step)));
    CHECK(rack.rack.isSilent());
}

TEST_CASE("each track goes to each place by its own amount")
{
    RackRig rack;
    rack.song.tracks[1].sends[0] = Volume{100};
    CHECK(rack.level() == doctest::Approx(2));
    rack.song.tracks[9].sends[0] = Volume{25};
    CHECK(rack.level() == doctest::Approx(2 + 2.5));

    Delay quieter = oneStep;
    quieter.volume = Volume{50};
    rack.song.effects[7] = quieter;
    rack.song.tracks[9].sends[7] = Volume{40};
    CHECK(rack.level() == doctest::Approx(2 + 2.5 + 2));
    rack.song.tracks[9].sends[0] = Volume{0};
    CHECK(rack.level() == doctest::Approx(2 + 2));
}

TEST_CASE("what came in before a send is turned down still comes back")
{
    RackRig rack;
    rack.song.tracks[0].sends[0] = Volume{100};
    rack.level();
    rack.song.tracks[0].sends[0] = Volume{0};
    CHECK(rack.play(step / 2).back() == doctest::Approx(1));
    CHECK_FALSE(rack.rack.isSilent());
    CHECK(rack.play(2 * step).back() == 0.0f);
    CHECK(rack.rack.isSilent());
}

TEST_CASE("an effect that is taken out or ended fades in 5 ms and leaves nothing behind")
{
    RackRig rack;
    rack.song.tracks[0].sends[0] = Volume{100};
    rack.level();
    bool isGone = false;
    SUBCASE("taken out")
    {
        rack.song.effects[0] = NoEffect{};
        isGone = true;
    }
    SUBCASE("ended") { rack.end(); }
    SUBCASE("another song is opened") { rack.leaveSong(); }

    const auto after = rack.play(step - 100);
    CHECK(after[0] > 0.9f);
    CHECK(steepest(after) < 0.01f);
    CHECK(after[250] == 0.0f);
    CHECK(isAllZero({after.begin() + 250, after.end()}));

    const auto later = rack.play(4 * step);
    CHECK(later.back() == doctest::Approx(isGone ? 0 : 1));
}

TEST_CASE("an effect that is switched off takes nothing in any more, and what it holds rings out")
{
    RackRig rack;
    rack.song.tracks[0].sends[0] = Volume{100};
    rack.level();
    rack.delay().isOn = false;
    const auto after = rack.play(3 * step);
    CHECK(after[step - 1] == doctest::Approx(1)); // What came in before is heard one step later.
    CHECK(std::abs(after[step + 500]) < 0.001f);
    CHECK(steepest(after) < 0.01f);
    CHECK(rack.rack.isSilent());
}

TEST_CASE("an effect that is off for a moment leaves a gap in the echoes and nothing else")
{
    RackRig rack;
    rack.song.tracks[0].sends[0] = Volume{100};
    rack.level();
    rack.delay().isOn = false;
    rack.play(step / 2);
    rack.delay().isOn = true;
    const auto after = rack.play(2 * step);
    CHECK(after[step / 2 - 1] == doctest::Approx(1));
    CHECK(std::abs(after[step - 1]) < 0.001f);
    CHECK(after[step + 500] == doctest::Approx(1));
    CHECK(steepest(after) < 0.01f);
}

TEST_CASE("an effect that is switched on again has its new settings and sends at once")
{
    RackRig rack;
    rack.song.tracks[0].sends[0] = Volume{100};
    rack.level();
    rack.delay().isOn = false;
    rack.play(3 * step);
    CHECK(rack.rack.isSilent());
    rack.delay().volume = Volume{50};
    rack.song.tracks[0].sends[0] = Volume{80};
    rack.play(step / 2);
    rack.delay().isOn = true;

    const auto after = rack.play(2 * step);
    CHECK(isAllZero({after.begin(), after.begin() + step}));
    CHECK(steepest(after) < 0.01f);
    CHECK(after[step + 300] == doctest::Approx(0.4)); // After the fade of 5 ms.
}

TEST_CASE("a sound that goes on over an end comes back without a jump at its start")
{
    RackRig rack;
    rack.song.tracks[0].sends[0] = Volume{100};
    rack.song.effects[0] = Delay{.left = EchoSteps{1},
        .repeats = Repeats{0},
        .highCut = HighCut{HighCut::highest},
        .volume = Volume{100}};
    rack.level();
    rack.end();
    CHECK(steepest(rack.play(4 * step)) < 0.01f);
}

TEST_CASE("another song starts with its sends in place, and a changed song moves there")
{
    RackRig rack;
    rack.song.tracks[0].sends[0] = Volume{100};
    rack.level();
    rack.leaveSong();
    rack.song.tracks[0].sends[0] = Volume{0};
    rack.song.tracks[1].sends[0] = Volume{100};
    const auto opened = rack.play(2 * step);
    CHECK(opened[step - 1] == 0.0f);
    CHECK(opened[step + 100] == doctest::Approx(2));

    rack.song.tracks[1].sends[0] = Volume{0};
    const auto changed = rack.play(2 * step);
    CHECK(changed[step + 480] == doctest::Approx(1).epsilon(0.05)); // Halfway through 20 ms.
    CHECK(steepest(changed) < 0.01f);
}

TEST_CASE("a send that automation slides is never later than one of its values")
{
    RackRig rack;
    rack.play(step);
    HeardRack wanted = rackOf(rack.song);
    constexpr int pieces = 2 * step / framesPerSlide;
    std::vector<float> heard;
    for (int piece = 0; piece < 2 * pieces; ++piece) {
        wanted.sends[0][0] = {std::min(100.0f, 100.0f * static_cast<float>(piece) / pieces), true};
        rack.playBlock(heard, wanted, framesPerSlide);
    }
    float furthest = 0;
    for (int frame = 0; frame < 2 * step; ++frame) {
        const float sent = std::min(1.0f, static_cast<float>(frame) / (pieces * framesPerSlide));
        furthest = std::max(furthest, std::abs(heard[static_cast<std::size_t>(step + frame)] - sent));
    }
    CHECK(furthest < 1.2f / pieces); // The high cut of the delay takes a moment, too.
}

TEST_CASE("effects come and go while automation slides them just as they do at rest")
{
    const Delay delay{.left = EchoSteps{1}, .right = EchoSteps{1}, .volume = Volume{80}};
    const TrackFilter filter{.type = TrackFilter::Type::high, .cutoff = Cutoff{100}, .resonance = Resonance{30}};
    const Reverb reverb{.length = ReverbLength{500}};
    const Gate gate{.threshold = GateThreshold{-6}};
    const Tremolo tremolo{.sync = false, .speed = TremoloSpeed{70}, .shape = TremoloShape{40}};
    const Crusher crusher{.bits = CrusherBits{2}, .rate = CrusherRate{3000}, .tone = CrusherTone{40}};
    const auto off = [](auto effect) {
        effect.isOn = false;
        return effect;
    };
    const std::vector<Effect> oneAfterTheOther{delay, off(delay), delay, NoEffect{}, filter, off(filter), filter,
        reverb, off(reverb), reverb, filter, gate, off(gate), gate, filter, gate, tremolo, off(tremolo), tremolo,
        filter, tremolo, crusher, off(crusher), crusher, filter, crusher, delay, NoEffect{}, reverb, delay};

    // The slides stand still. So only their marks make a difference, if anything does.
    const auto wantedFor = [](const Song& song, bool slides) {
        HeardRack wanted = rackOf(song);
        for (auto& sends : wanted.sends)
            sends[0].slides = slides;
        std::vector<HeardValue*> settings;
        if (auto* echoes = std::get_if<HeardDelay>(&wanted.effects[0]))
            settings = {&echoes->repeats, &echoes->highCut, &echoes->volume};
        else if (auto* room = std::get_if<HeardReverb>(&wanted.effects[0]))
            settings = {&room->length, &room->lowCut, &room->highCut, &room->volume};
        else if (auto* tones = std::get_if<HeardFilter>(&wanted.effects[0]))
            settings = {&tones->cutoff, &tones->resonance};
        else if (auto* doors = std::get_if<HeardGate>(&wanted.effects[0]))
            settings = {&doors->threshold, &doors->attack, &doors->hold, &doors->release};
        else if (auto* waves = std::get_if<HeardTremolo>(&wanted.effects[0]))
            settings = {&waves->speed, &waves->depth, &waves->shape, &waves->stereo};
        else if (auto* steps = std::get_if<HeardCrusher>(&wanted.effects[0]))
            settings = {&steps->bits, &steps->rate, &steps->tone, &steps->volume};
        for (HeardValue* setting : settings)
            setting->slides = slides;
        return wanted;
    };
    const auto soundWith = [&](bool slides, int blocksOfEach) {
        RackRig rack;
        rack.song.tracks[0].sends[0] = Volume{70};
        rack.song.tracks[3].sends[0] = Volume{20};
        TrackBuffers nothing(RackRig::blockFrames);
        const TrackBlocks tracks = rack.buffers.blocks(RackRig::blockFrames);
        std::vector<float> heard;
        for (int block = 0; block < static_cast<int>(oneAfterTheOther.size()) * blocksOfEach; ++block) {
            rack.song.effects[0] = oneAfterTheOther[static_cast<std::size_t>(block / blocksOfEach)];
            const HeardRack wanted = wantedFor(rack.song, slides);
            for (const StereoBlock& track : tracks)
                for (const auto side : {track.left, track.right})
                    std::ranges::fill(side, 1.0f);
            rack.rack.filter(tracks, nothing.blocks(RackRig::blockFrames), wanted, std::nullopt, 700);
            for (const StereoBlock& track : tracks)
                heard.insert(heard.end(), track.left.begin(), track.left.end());
            std::vector<float> left(RackRig::blockFrames);
            std::vector<float> right(RackRig::blockFrames);
            rack.rack.addTo({left, right}, tracks, wanted, 700);
            heard.insert(heard.end(), left.begin(), left.end());
        }
        return heard;
    };
    for (const int blocks : {3, 40}) { // Before the last change is over, and long after.
        CAPTURE(blocks);
        CHECK((soundWith(true, blocks) == soundWith(false, blocks)));
    }
}

TEST_CASE("a reverb sounds for the tracks that send to it, and takes the place of a delay without its echoes")
{
    RackRig rack;
    rack.song.effects[2] = Reverb{.length = ReverbLength{400}};
    CHECK(isAllZero(rack.play(2 * step)));
    rack.song.tracks[0].sends[2] = Volume{100};
    CHECK_FALSE(isAllZero(rack.play(2 * step)));
    CHECK_FALSE(rack.rack.isSilent());
    CHECK_FALSE(isAllZero(rack.play(step, false)));
    rack.play(12 * step, false);
    CHECK(rack.rack.isSilent());

    rack.song.effects[2] = NoEffect{};
    rack.song.tracks[0].sends[0] = Volume{100};
    rack.level();
    rack.song.effects[0] = Reverb{.length = ReverbLength{400}, .gap = ReverbGap{250}};
    const auto after = rack.play(step, false);
    CHECK(after[0] > 0.9f);
    CHECK(isAllZero({after.begin() + 250, after.end()}));
    CHECK(rack.rack.isSilent());
}

TEST_CASE("a reverb that is taken out or ended fades in 5 ms and leaves nothing behind")
{
    RackRig rack;
    rack.song.effects[0] = Reverb{.lowCut = LowCut{LowCut::lowest}};
    rack.song.tracks[0].sends[0] = Volume{100};
    rack.play(step);
    SUBCASE("taken out") { rack.song.effects[0] = NoEffect{}; }
    SUBCASE("a delay instead") { rack.song.effects[0] = oneStep; }
    SUBCASE("ended") { rack.end(); }
    SUBCASE("another song is opened") { rack.leaveSong(); }
    const auto after = rack.play(step - 100, false);
    CHECK_FALSE(isAllZero({after.begin(), after.begin() + 100}));
    CHECK(isAllZero({after.begin() + 250, after.end()}));
    CHECK(rack.rack.isSilent());
}

TEST_CASE("a reverb that is switched off rings out and takes nothing in any more")
{
    RackRig rack;
    rack.song.effects[0] = Reverb{.length = ReverbLength{400}};
    rack.song.tracks[0].sends[0] = Volume{100};
    rack.play(step);
    std::get<Reverb>(rack.song.effects[0]).isOn = false;
    const auto after = rack.play(step);
    CHECK_FALSE(isAllZero({after.begin() + 250, after.end()}));
    rack.play(12 * step, false);
    CHECK(rack.rack.isSilent());
    CHECK(isAllZero(rack.play(step)));
}

TEST_CASE("a compressor starts afresh once, and only when it is told to")
{
    SlowCompressor told(NoEffect{});
    told.rack.startAfresh();
    CHECK(told.isLikeNew());
    SlowCompressor notTold(NoEffect{});
    CHECK_FALSE(notTold.isLikeNew());
}

TEST_CASE("a compressor goes on as before while something rings into it")
{
    Effect ringing;
    SUBCASE("a filter") { ringing = TrackFilter{.cutoff = Cutoff{100}, .resonance = Resonance{100}}; }
    SUBCASE("an EQ")
    {
        Eq eq;
        eq.bands[1] = {.frequency = EqFrequency{100}, .gain = EqGain{EqGain::highest}, .q = EqQ{EqQ::highest}};
        ringing = eq;
    }
    SlowCompressor one(ringing);
    SlowCompressor other(ringing);
    REQUIRE(one.rack.isRinging());
    one.rack.startAfresh();
    for (int block = 0; block < 3; ++block)
        CHECK(one.play(0) == other.play(0));

    for (int block = 0; block < 5000 && one.rack.isRinging(); ++block)
        one.play(0);
    REQUIRE(one.rack.isSilent());
    CHECK_FALSE(one.rack.isAtRest());
    one.rack.startAfresh();
    one.play(0);
    CHECK(one.rack.isAtRest());
}

TEST_CASE("at Play, a compressor lets go as before of what still rings into it, long after its Sidechain has ended")
{
    constexpr TrackFilter ringing{.cutoff = Cutoff{100}, .resonance = Resonance{100}};
    SlowCompressor told(ringing);
    SlowCompressor notTold(ringing);
    for (SlowCompressor* each : {&told, &notTold}) {
        std::get<Compressor>(each->song.effects[1]).sidechain = CompressorSidechain{7}; // It is silent.
        for (int block = 0; block < 10; ++block)
            each->play(0);
    }
    REQUIRE(told.rack.isRinging());
    told.rack.startAfresh();
    for (int block = 0; block < 3; ++block)
        CHECK(told.play(0) == notTold.play(0));
}

TEST_CASE("a compressor starts afresh while something rings on a track that does not go through it")
{
    constexpr TrackFilter ringing{.cutoff = Cutoff{100}, .resonance = Resonance{100}};
    for (const bool isTold : {true, false}) {
        CAPTURE(isTold);
        SlowCompressor one(ringing, 1);
        for (int block = 0; block < 10; ++block)
            one.play(0);
        REQUIRE(one.rack.isRinging());
        if (isTold)
            one.rack.startAfresh();
        CHECK(one.isLikeNew() == isTold);
    }
}

TEST_CASE("at Play, no amount jumps where something from an earlier place still rings into it")
{
    constexpr TrackFilter ringing{.cutoff = Cutoff{100}, .resonance = Resonance{100}};
    for (const Effect& effect : allThatTracksGoThrough()) {
        CAPTURE(effect.index());
        SlowCompressor told(ringing);
        SlowCompressor notTold(ringing);
        SlowCompressor without(ringing);
        for (SlowCompressor* each : {&told, &notTold, &without}) {
            each->song.effects[1] = effect;
            each->song.tracks[0].sends[1] = Volume{0};
            for (int block = 0; block < 200; ++block) // Until a compressor has let go.
                each->play(0.3f);
            for (int block = 0; block < 10; ++block)
                each->play(0);
        }
        REQUIRE(told.rack.isRinging());
        for (SlowCompressor* each : {&told, &notTold})
            each->song.tracks[0].sends[1] = Volume{100};
        told.rack.startAfresh();
        bool changesSomething = false;
        for (int block = 0; block < 20; ++block) {
            const std::vector<float> usualWay = notTold.play(0);
            CHECK((told.play(0) == usualWay));
            changesSomething = changesSomething || without.play(0) != usualWay;
        }
        CHECK(changesSomething);
    }
}

TEST_CASE("at Play, every amount is there at once while something rings only in a later place")
{
    constexpr TrackFilter ringing{.cutoff = Cutoff{100}, .resonance = Resonance{100}};
    for (const Effect& effect : allThatTracksGoThrough()) {
        CAPTURE(effect.index());
        SlowCompressor one(NoEffect{}, 1);
        one.song.effects[0] = effect;
        one.song.effects[1] = ringing;
        one.song.tracks[1].sends = noSends;
        one.song.tracks[1].sends[1] = Volume{100};
        one.song.tracks[0].sends = noSends;
        for (int block = 0; block < 50; ++block)
            one.play(0.3f);
        for (int block = 0; block < 10; ++block)
            one.play(0);
        REQUIRE(one.rack.isRinging());
        one.song.tracks[0].sends[0] = Volume{100};
        one.rack.startAfresh();
        CHECK(one.isLikeNew());
    }
}

TEST_CASE("two tracks through one gate have a door each, and an echo rings on after the door is shut")
{
    constexpr float loud = 0.3f;
    constexpr float quiet = 0.01f; // The door opens over 0.04, and shuts under 0.02.
    constexpr int change = step / 2;
    const auto isAll = [](const std::vector<float>& sound, int from, int to, float level) {
        return std::all_of(sound.begin() + from, sound.begin() + to, [=](float sample) { return sample == level; });
    };
    for (const std::size_t placeOfGate : {0, 1}) {
        CAPTURE(placeOfGate);
        Song song;
        song.effects.fill(NoEffect{});
        song.effects[placeOfGate] = Gate{};
        song.effects[1 - placeOfGate] = oneStep;
        song.tracks[0].sends[placeOfGate] = song.tracks[1].sends[placeOfGate] = Volume{100};
        song.tracks[0].sends[1 - placeOfGate] = Volume{100};
        const HeardRack wanted = rackOf(song);

        EffectRack rack(sampleRate, RackRig::blockFrames);
        TrackBuffers buffers(RackRig::blockFrames), nothing(RackRig::blockFrames);
        const TrackBlocks tracks = buffers.blocks(RackRig::blockFrames);
        std::vector<float> first, second, echoes;
        for (int frame = 0; frame < 3 * step; frame += RackRig::blockFrames) {
            for (const std::span<float> side : {tracks[0].left, tracks[0].right})
                std::ranges::fill(side, frame < change ? loud : quiet);
            for (const std::span<float> side : {tracks[1].left, tracks[1].right})
                std::ranges::fill(side, frame < change ? quiet : loud);
            rack.filter(tracks, nothing.blocks(RackRig::blockFrames), wanted, std::nullopt, step);
            first.insert(first.end(), tracks[0].left.begin(), tracks[0].left.end());
            second.insert(second.end(), tracks[1].left.begin(), tracks[1].left.end());
            std::vector<float> left(RackRig::blockFrames), right(RackRig::blockFrames);
            rack.addTo({left, right}, tracks, wanted, step);
            echoes.insert(echoes.end(), left.begin(), left.end());
        }
        // With the usual settings, a door is open after 1 ms and shut after 70 ms.
        constexpr int isOpen = 100, isShut = change + 4000;
        CHECK(isAll(first, isOpen, change, loud));
        CHECK(isAll(first, isShut, 3 * step, 0));
        CHECK(isAll(second, 0, change, 0));
        CHECK(isAll(second, change + isOpen, 3 * step, loud));

        CHECK(echoes[isShut + 1000] == doctest::Approx(loud).epsilon(0.01));
        CHECK(std::abs(echoes[step + isShut + 100]) < 0.0001f); // Of the quiet rest, there is no echo.
    }
}

TEST_CASE("the screen gets how much each of two compressors squashes, and nothing from any other place")
{
    SlowCompressor one(TrackFilter{}, 2);
    one.song.effects = {TrackFilter{}, Compressor{.threshold = CompressorThreshold{-36}}, Eq{},
        Compressor{.threshold = CompressorThreshold{-24}}, Reverb{}, Delay{}, NoEffect{},
        Compressor{.threshold = CompressorThreshold{-36}}};
    one.song.tracks[0].sends.fill(Volume{100});
    one.song.tracks[0].sends[3] = one.song.tracks[0].sends[7] = Volume{0};
    one.song.tracks[2].sends[3] = Volume{100};
    WatchedPlaces screen;
    screen.watch(true);
    const auto now = [&](float level, int blocks = 300) {
        for (int block = 0; block < blocks; ++block) {
            screen.take();
            one.play(level, &screen);
        }
        return screen.take();
    };
    const SquashOfPlaces loud = now(0.3f);
    for (const std::size_t place : {0u, 2u, 4u, 5u, 6u, 7u})
        CHECK(loud[place] == 0);
    CHECK(loud[3] > 3);
    CHECK(loud[1] == doctest::Approx(loud[3] + 9).epsilon(0.01)); // The threshold is 12 dB lower, at 4:1.
    CHECK(now(0.0001f, 2000) == SquashOfPlaces{});

    now(0.3f);
    SUBCASE("one is switched off") { std::get<Compressor>(one.song.effects[1]).isOn = false; }
    SUBCASE("one is taken out") { one.song.effects[1] = NoEffect{}; }
    SUBCASE("another effect takes the place of one") { one.song.effects[1] = Eq{}; }
    const SquashOfPlaces after = now(0.3f, 1);
    CHECK(after[1] == 0);
    CHECK(after[3] == doctest::Approx(loud[3]).epsilon(0.01));
}

TEST_CASE("the screen gets how far each of two gates is open, and nothing from any other place")
{
    Song song;
    const Gate slow{.threshold = GateThreshold{-40}, .attack = GateAttack{100}};
    song.effects = {Compressor{}, slow, Eq{}, Gate{}, Reverb{}, Pumper{}, NoEffect{}, Gate{}};
    for (const std::size_t place : {0u, 1u, 2u, 4u, 5u})
        song.tracks[0].sends[place] = Volume{100};
    song.tracks[2].sends[3] = Volume{100};
    EffectRack rack(sampleRate, RackRig::blockFrames);
    TrackBuffers buffers(RackRig::blockFrames), earlierBuffers(RackRig::blockFrames);
    WatchedPlaces screen;
    screen.watch(true);
    const auto now = [&](float level, int blocks) {
        for (int block = 0; block < blocks; ++block) {
            const TrackBlocks tracks = buffers.blocks(RackRig::blockFrames);
            const TrackBlocks earlier = earlierBuffers.blocks(RackRig::blockFrames);
            for (std::size_t track = 0; track < tracks.size(); ++track) {
                tracks[track].clear();
                earlier[track].clear();
            }
            for (const std::size_t track : {0u, 2u})
                std::ranges::fill(tracks[track].left, level);
            screen.take();
            rack.filter(tracks, earlier, rackOf(song), std::nullopt, step, {.gates = &screen});
        }
        return screen.take();
    };
    const OpeningOfPlaces openings = now(fullLevel, 24); // 50 ms, which is half of the longer Attack.
    CHECK(openings[1] == doctest::Approx(0.5).epsilon(0.01));
    CHECK(openings[3] == 1);
    CHECK(std::ranges::count(openings, 0.0f) == allEffectPlaceCount - 2);

    SUBCASE("they shut") { CHECK(now(0, 100) == OpeningOfPlaces{}); }
    const auto checkThatOnlyTheOtherIsLeft = [&] {
        const OpeningOfPlaces after = now(fullLevel, 1);
        CHECK(after[1] == 0);
        CHECK(after[3] == 1);
    };
    SUBCASE("one is switched off")
    {
        std::get<Gate>(song.effects[1]).isOn = false;
        checkThatOnlyTheOtherIsLeft();
    }
    SUBCASE("one is taken out")
    {
        song.effects[1] = NoEffect{};
        checkThatOnlyTheOtherIsLeft();
    }
    SUBCASE("another effect takes the place of one")
    {
        song.effects[1] = Compressor{};
        checkThatOnlyTheOtherIsLeft();
    }
}

TEST_CASE("the screen gets how loud the sound is that goes into each Tube drive: the loudest track, with its amount")
{
    constexpr int frames = 100;
    Song song;
    song.effects = {Compressor{}, TubeDrive{}, Eq{}, TubeDrive{}, Reverb{}, Pumper{}, NoEffect{}, TubeDrive{}};
    for (const std::size_t place : {0u, 1u, 2u, 4u, 5u})
        song.tracks[4].sends[place] = Volume{100};
    song.tracks[0].sends[3] = Volume{50};
    song.tracks[2].sends[3] = Volume{100};
    EffectRack rack(sampleRate, frames);
    TrackBuffers buffers(frames), earlierBuffers(frames);
    WatchedPlaces screen;
    screen.watch(true);
    const auto now = [&](float level) {
        const TrackBlocks tracks = buffers.blocks(frames);
        const TrackBlocks earlier = earlierBuffers.blocks(frames);
        for (std::size_t track = 0; track < tracks.size(); ++track) {
            tracks[track].clear();
            earlier[track].clear();
        }
        std::ranges::fill(tracks[0].left, level);
        tracks[2].right[frames / 2] = -0.75f * level; // One sample is enough, on either side.
        std::ranges::fill(tracks[6].left, 2 * level); // It goes nowhere.
        screen.take();
        const HeardRack wanted = rackOf(song);
        rack.filter(tracks, earlier, wanted, std::nullopt, step, {.loudnessIn = &screen});
        return screen.take();
    };
    song.tracks[4].sends[1] = Volume{0};
    LoudnessIntoPlaces expected{};
    expected[3] = 0.75f; // And not the half of track 1.
    CHECK(now(fullLevel) == expected);
    CHECK(now(0) == LoudnessIntoPlaces{});
    song.tracks[0].sends[1] = Volume{100};
    expected[1] = 1;
    CHECK(now(fullLevel) == expected);

    const auto checkThatOnlyTheOtherIsLeft = [&] {
        expected[1] = 0;
        CHECK(now(fullLevel) == expected);
    };
    SUBCASE("one is switched off")
    {
        std::get<TubeDrive>(song.effects[1]).isOn = false;
        checkThatOnlyTheOtherIsLeft();
    }
    SUBCASE("another effect takes the place of one")
    {
        song.effects[1] = Compressor{};
        checkThatOnlyTheOtherIsLeft();
    }
}

TEST_CASE("the screen gets how loud each of two reverbs is by itself, until its tail has ended")
{
    WatchedPlaces screen;
    screen.watch(true);
    RackRig one;
    one.screen = &screen;
    one.song.effects[0] = NoEffect{};
    one.song.effects[1] = Reverb{};
    one.song.tracks[3].sends[1] = Volume{100};
    one.play(step);
    CHECK(one.loudest > 0);
    CHECK(screen.take()[1] * fullLevel == doctest::Approx(one.loudest));

    RackRig rack;
    rack.screen = &screen;
    rack.song.effects = {oneStep, Reverb{}, Eq{}, Reverb{.volume = Volume{20}}, NoEffect{}, Compressor{}, TrackFilter{},
        Reverb{}};
    rack.song.tracks[3].sends.fill(Volume{100});
    rack.song.tracks[3].sends[7] = Volume{0};
    screen.watch(false);
    screen.watch(true);
    rack.play(step);
    const LoudnessOfPlaces both = screen.take();
    for (const std::size_t place : {0u, 2u, 4u, 5u, 6u, 7u})
        CHECK(both[place] == 0);
    CHECK(both[3] > 0);
    CHECK(both[1] > both[3]);

    SUBCASE("one is switched off while its tail can be heard")
    {
        std::get<Reverb>(rack.song.effects[1]).isOn = false;
        CHECK_FALSE(isAllZero(rack.play(RackRig::blockFrames, false)));
        CHECK(rack.rack.isRinging());
        CHECK(screen.take()[1] == 0);
    }
    SUBCASE("another effect takes the place of one")
    {
        rack.song.effects[1] = oneStep;
        rack.play(RackRig::blockFrames, false);
        CHECK(screen.take()[1] == 0);
    }
    SUBCASE("no sound comes any more")
    {
        rack.play(2 * step, false);
        const float before = screen.take()[1];
        CHECK(before > 0);
        rack.play(8 * step, false);
        screen.take();
        rack.play(RackRig::blockFrames, false);
        const float later = screen.take()[1];
        CHECK(later > 0);
        CHECK(later < before / 2);
        for (int second = 0; second < 6; ++second)
            rack.play(8 * step, false);
        CHECK_FALSE(rack.rack.isRinging());
        screen.take();
        CHECK(screen.take() == LoudnessOfPlaces{});
        return;
    }
    CHECK(screen.take()[3] > 0); // The other one goes on.
}

TEST_CASE("the screen gets how loud it is what goes into one delay or reverb, and how long a step is")
{
    for (const Effect& effect : {Effect{oneStep}, Effect{Reverb{}}}) {
        CAPTURE(effect.index());
        RackRig rack;
        RackRig alone;
        WatchedSends watched;
        watched.prepare(sampleRate);
        watched.watch(3);
        rack.sends = &watched;
        for (RackRig* each : {&rack, &alone}) {
            each->song.effects[3] = effect;
            each->song.tracks[0].sends[3] = Volume{100};
            each->song.tracks[2].sends[3] = Volume{50};
            each->song.tracks[4].sends[0] = Volume{100}; // To another place.
            each->shareOfRight = -0.5f;
        }
        CHECK(rack.play(step) == alone.play(step)); // The sound is the same as when nobody looks.
        const auto pieces = watched.takeNew();
        REQUIRE(pieces.size() == 25);
        for (const SentPiece& piece : pieces) {
            CHECK(piece.left * fullLevel == doctest::Approx(1 + 3 * 0.5));
            CHECK(piece.right * fullLevel == doctest::Approx(0.5 * (1 + 3 * 0.5)));
            CHECK(piece.stepSeconds == doctest::Approx(step / sampleRate));
        }
        CHECK(watched.takeNew().empty());
    }
}

TEST_CASE("the screen gets how loud each side of the sound is that goes into each delay: all that tracks send there")
{
    RackRig rack;
    RackRig alone;
    WatchedDelays watched;
    watched.watch(true);
    rack.delays = &watched;
    for (RackRig* each : {&rack, &alone}) {
        each->song.effects = {oneStep, Reverb{}, Compressor{}, oneStep};
        for (const std::size_t place : {0u, 1u, 2u})
            each->song.tracks[4].sends[place] = Volume{100};
        each->song.tracks[0].sends[3] = Volume{100};
        each->song.tracks[2].sends[3] = Volume{50};
        each->shareOfRight = -0.5f;
    }
    CHECK(rack.play(step) == alone.play(step)); // The sound is the same as when nobody looks.
    const LoudnessIntoDelays found = watched.take();
    CHECK(found.left[0] * fullLevel == doctest::Approx(5));
    CHECK(found.right[0] * fullLevel == doctest::Approx(2.5));
    CHECK(found.left[3] * fullLevel == doctest::Approx(1 + 3 * 0.5));
    CHECK(found.right[3] * fullLevel == doctest::Approx(0.5 * (1 + 3 * 0.5)));
    CHECK(std::ranges::count(found.left, 0.0f) == allEffectPlaceCount - 2);
    CHECK(std::ranges::count(found.right, 0.0f) == allEffectPlaceCount - 2);

    rack.delay().isOn = false;
    rack.play(step / 2); // Longer than any fade.
    REQUIRE(rack.rack.isRinging());
    watched.take();
    rack.play(RackRig::blockFrames);
    CHECK(watched.take().left[0] == 0);
}

TEST_CASE("the screen gets how much of the echoes Duck holds back, for the delay that has it")
{
    RackRig rack;
    WatchedDelays watched;
    watched.watch(true);
    rack.delays = &watched;
    Delay ducked = oneStep;
    ducked.duck = DuckAmount{60};
    rack.song.effects = {oneStep, ducked};
    for (const std::size_t place : {0u, 1u})
        rack.song.tracks[0].sends[place] = Volume{100};
    rack.play(step);
    CHECK(watched.take().heldBack[1] == doctest::Approx(0.6).epsilon(0.01));
    CHECK(watched.take().heldBack[0] == 0);
    rack.song.tracks[0].sends[1] = Volume{0};
    rack.play(10 * step);
    watched.take();
    rack.play(RackRig::blockFrames);
    CHECK(watched.take().heldBack[1] < 0.01f);
}

TEST_CASE("while nothing goes into the delay on screen, silence goes there, also as long as echoes still come")
{
    RackRig rack;
    WatchedSends watched;
    watched.prepare(sampleRate);
    watched.watch(0);
    rack.sends = &watched;
    rack.song.tracks[0].sends[0] = Volume{100};
    rack.play(step);
    REQUIRE(watched.takeNew().back().left > 0);

    bool isSounding = true;
    SUBCASE("it is switched off") { rack.delay().isOn = false; }
    SUBCASE("no track sends anything") { rack.song.tracks[0].sends[0] = Volume{0}; }
    SUBCASE("the tracks are silent") { isSounding = false; }
    rack.play(step / 2, isSounding); // Longer than any fade.
    REQUIRE(rack.rack.isRinging());
    watched.takeNew();
    rack.play(step / 5, isSounding);
    constexpr SentPiece silence{.stepSeconds = static_cast<float>(step / sampleRate)};
    CHECK(watched.takeNew() == std::vector<SentPiece>(5, silence));
}

TEST_CASE("nothing goes to the screen from a place that no delay and no reverb is in")
{
    RackRig rack;
    WatchedSends watched;
    watched.prepare(sampleRate);
    rack.sends = &watched;
    rack.song.effects = {oneStep, NoEffect{}, TrackFilter{}, Eq{}, Compressor{}, Pumper{}, NoEffect{}, Reverb{}};
    rack.song.tracks[0].sends.fill(Volume{100});
    for (const int place : {1, 2, 3, 4, 5, 6}) {
        CAPTURE(place);
        watched.watch(place);
        rack.play(step);
        CHECK(watched.takeNew().empty());
    }
}

TEST_CASE("the screen gets how loud the loudest of the amps in a place is, and nothing while the place is off")
{
    WatchedPlaces screen;
    screen.watch(true);
    Song song;
    song.effects.fill(NoEffect{});
    song.effects[1] = Amp{};
    song.effects[6] = Reverb{};
    song.tracks[0].sends[1] = song.tracks[0].sends[6] = Volume{100};
    song.tracks[4].sends[1] = Volume{25};
    EffectRack rack(sampleRate, RackRig::blockFrames);
    TrackBuffers buffers{RackRig::blockFrames}, earlierBuffers{RackRig::blockFrames};
    const auto loudestAfter = [&](int blocks) {
        float most = 0;
        for (int block = 0; block < blocks; ++block) {
            const TrackBlocks tracks = buffers.blocks(RackRig::blockFrames);
            const TrackBlocks earlier = earlierBuffers.blocks(RackRig::blockFrames);
            for (std::size_t track = 0; track < tracks.size(); ++track) {
                earlier[track].clear();
                for (const auto side : {tracks[track].left, tracks[track].right})
                    for (std::size_t frame = 0; frame < side.size(); ++frame)
                        side[frame] = frame % 50 < 25 ? 0.1f : -0.1f;
            }
            const HeardRack wanted = rackOf(song);
            rack.filter(tracks, earlier, wanted, std::nullopt, step, {.reverbs = &screen});
            for (const float sample : tracks[0].left)
                most = std::max(most, std::abs(sample));
            std::vector<float> left(RackRig::blockFrames), right(RackRig::blockFrames);
            rack.addTo({left, right}, tracks, wanted, step, {.reverbs = &screen});
        }
        return most;
    };
    const float most = loudestAfter(50);
    const LoudnessOfPlaces loud = screen.take();
    CHECK(loud[1] * fullLevel == doctest::Approx(most));
    CHECK(loud[6] > 0);
    CHECK(std::ranges::count(loud, 0.0f) == allEffectPlaceCount - 2);

    SUBCASE("it is switched off") { std::get<Amp>(song.effects[1]).isOn = false; }
    SUBCASE("it is taken out") { song.effects[1] = NoEffect{}; }
    SUBCASE("another effect takes its place") { song.effects[1] = Eq{}; }
    loudestAfter(1);
    const LoudnessOfPlaces after = screen.take();
    CHECK(after[1] == 0);
    CHECK(after[6] > 0);
}

TEST_CASE("another song has new compressors")
{
    SlowCompressor one(NoEffect{});
    std::vector<float> left(static_cast<std::size_t>(shortFadeFrames(sampleRate)));
    std::vector<float> right(left.size());
    one.rack.leaveSong({left, right}, 1);
    CHECK(one.isLikeNew());
}
