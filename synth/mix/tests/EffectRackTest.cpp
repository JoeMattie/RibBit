#include "synth/mix/EffectRack.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <variant>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr int step = 6000;
constexpr Delay oneStep{.left = EchoSteps{1}, .right = EchoSteps{1}, .repeats = Repeats{0}, .volume = Volume{100}};

/// A rack that gets a steady sound from every track, as loud as the number of the track.
struct Rack {
    Rack()
    {
        song.effects.fill(NoEffect{});
        song.effects[0] = oneStep;
    }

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
        for (std::size_t track = 0; track < tracks.size(); ++track)
            for (const auto side : {tracks[track].left, tracks[track].right})
                std::ranges::fill(side, isSounding ? static_cast<float>(track + 1) : 0.0f);
        std::vector<float> outLeft(tracks[0].left.size());
        std::vector<float> outRight(outLeft.size());
        rack.addTo({outLeft, outRight}, tracks, wanted, step);
        rack.addEndsTo({outLeft, outRight});
        left.insert(left.end(), outLeft.begin(), outLeft.end());
    }

    Delay& delay() { return std::get<Delay>(song.effects[0]); }

    /// Once everything has arrived.
    float level() { return play(4 * step).back(); }

    static constexpr int blockFrames = 100;
    Song song;
    EffectRack rack{sampleRate, blockFrames};
    TrackBuffers buffers{blockFrames};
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

} // namespace

TEST_CASE("nothing comes back until a track sends something")
{
    Rack rack;
    CHECK(isAllZero(rack.play(4 * step)));
    CHECK(rack.rack.isSilent());
    rack.song.tracks[4].sends[3] = Volume{100}; // Nothing stands there.
    CHECK(isAllZero(rack.play(4 * step)));
    CHECK(rack.rack.isSilent());
}

TEST_CASE("each track goes to each place by its own amount")
{
    Rack rack;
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
    Rack rack;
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
    Rack rack;
    rack.song.tracks[0].sends[0] = Volume{100};
    rack.level();
    bool isGone = false;
    SUBCASE("taken out")
    {
        rack.song.effects[0] = NoEffect{};
        isGone = true;
    }
    SUBCASE("ended") { rack.rack.end(1); }
    SUBCASE("another song is opened") { rack.rack.leaveSong(1); }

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
    Rack rack;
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
    Rack rack;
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
    Rack rack;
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
    Rack rack;
    rack.song.tracks[0].sends[0] = Volume{100};
    rack.song.effects[0] = Delay{.left = EchoSteps{1},
        .repeats = Repeats{0},
        .highCut = HighCut{HighCut::highest},
        .volume = Volume{100}};
    rack.level();
    rack.rack.end(1);
    CHECK(steepest(rack.play(4 * step)) < 0.01f);
}

TEST_CASE("another song starts with its sends in place, and a changed song moves there")
{
    Rack rack;
    rack.song.tracks[0].sends[0] = Volume{100};
    rack.level();
    rack.rack.leaveSong(1);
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
    Rack rack;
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
    const auto off = [](auto effect) {
        effect.isOn = false;
        return effect;
    };
    const std::vector<Effect> oneAfterTheOther{delay, off(delay), delay, NoEffect{}, filter, off(filter), filter, reverb,
        off(reverb), reverb, filter, delay, NoEffect{}, reverb, delay};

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
        for (HeardValue* setting : settings)
            setting->slides = slides;
        return wanted;
    };
    const auto soundWith = [&](bool slides, int blocksOfEach) {
        Rack rack;
        rack.song.tracks[0].sends[0] = Volume{70};
        rack.song.tracks[3].sends[0] = Volume{20};
        TrackBuffers nothing(Rack::blockFrames);
        const TrackBlocks tracks = rack.buffers.blocks(Rack::blockFrames);
        std::vector<float> heard;
        for (int block = 0; block < static_cast<int>(oneAfterTheOther.size()) * blocksOfEach; ++block) {
            rack.song.effects[0] = oneAfterTheOther[static_cast<std::size_t>(block / blocksOfEach)];
            const HeardRack wanted = wantedFor(rack.song, slides);
            for (const StereoBlock& track : tracks)
                for (const auto side : {track.left, track.right})
                    std::ranges::fill(side, 1.0f);
            rack.rack.filter(tracks, nothing.blocks(Rack::blockFrames), wanted);
            for (const StereoBlock& track : tracks)
                heard.insert(heard.end(), track.left.begin(), track.left.end());
            std::vector<float> left(Rack::blockFrames);
            std::vector<float> right(Rack::blockFrames);
            rack.rack.addTo({left, right}, tracks, wanted, 700);
            rack.rack.addEndsTo({left, right});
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
    Rack rack;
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
    Rack rack;
    rack.song.effects[0] = Reverb{.lowCut = LowCut{LowCut::lowest}};
    rack.song.tracks[0].sends[0] = Volume{100};
    rack.play(step);
    SUBCASE("taken out") { rack.song.effects[0] = NoEffect{}; }
    SUBCASE("a delay instead") { rack.song.effects[0] = oneStep; }
    SUBCASE("ended") { rack.rack.end(1); }
    SUBCASE("another song is opened") { rack.rack.leaveSong(1); }
    const auto after = rack.play(step - 100, false);
    CHECK_FALSE(isAllZero({after.begin(), after.begin() + 100}));
    CHECK(isAllZero({after.begin() + 250, after.end()}));
    CHECK(rack.rack.isSilent());
}

TEST_CASE("a reverb that is switched off rings out and takes nothing in any more")
{
    Rack rack;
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
