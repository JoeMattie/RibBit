// A crusher in the song that plays, in the rack and on Master.

#include "synth/engine/tests/GainsInSongRig.h"
#include "synth/mix/HeardValue.h"

#include <span>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr Crusher rough{.bits = CrusherBits{2}, .rate = CrusherRate{2000}};
constexpr Crusher coarsest{.bits = CrusherBits{1}, .rate = CrusherRate{1000}};
constexpr Crusher nothingToCrush{
    .bits = CrusherBits{16}, .rate = CrusherRate{48000}, .cleanBass = CrusherBass{200}};

constexpr int stepsToNextNote = 8;

/// Two short notes on track 1, with a rest after each.
Song notesWithRests(const Effect& effect)
{
    Song song = notesThrough(effect);
    song.instruments[0].controls = {{"attack", 1.0}, {"decay", 50.0}, {"sustain", 0.0}, {"release", 10.0}};
    for (int each = 0; each < stepCount; ++each)
        if (each != 0 && each != stepsToNextNote)
            slotIn(song, 0, {0, each}) = Empty{};
    return song;
}

/// The same song with this effect on Master instead of the rack.
Song onMaster(Song song, const Effect& effect)
{
    song.effects.fill(NoEffect{});
    song.masterEffects[1] = effect;
    return song;
}

float loudest(std::span<const float> sound)
{
    float most = 0;
    for (const float sample : sound)
        most = std::max(most, std::abs(sample));
    return most;
}

} // namespace

TEST_CASE("the song keeps every sample while a crusher is off, no track goes through it or it has nothing to crush")
{
    Song song = notesThrough(rough);
    song.tempo = Tempo{133};
    song.instruments[0].controls["lfo_target"] = std::string("cutoff");
    song.instruments[0].controls["lfo_amount"] = 60.0;
    Song dry = song;
    dry.effects.fill(NoEffect{});
    const Sound expected = soundOf(dry, pattern);
    REQUIRE(soundOf(song, pattern) != expected);
    REQUIRE(soundOf(onMaster(song, rough), pattern) != expected);
    constexpr Crusher off{.isOn = false};
    SUBCASE("off") { song.effects[1] = off; }
    SUBCASE("off, on Master") { song = onMaster(song, off); }
    SUBCASE("no track") { song.tracks[0].sends[1] = Volume{0}; }
    SUBCASE("only another track")
    {
        song.tracks[0].sends[1] = Volume{0};
        song.tracks[1].sends[1] = Volume{100};
    }
    SUBCASE("nothing to crush") { song.effects[1] = nothingToCrush; }
    SUBCASE("nothing to crush, on Master") { song = onMaster(song, nothingToCrush); }
    CHECK(soundOf(song, pattern) == expected);
}

TEST_CASE("the rests between the notes stay silent through a crusher, also at 1 bit")
{
    Song song = notesWithRests(coarsest);
    SUBCASE("in the rack") {}
    SUBCASE("on Master") { song = onMaster(song, coarsest); }
    constexpr std::size_t framesOfNote = stepsToNextNote * step;
    const Sound sound = soundOf(song, 2 * stepsToNextNote * step);
    for (const auto& note : {std::span(sound).first(framesOfNote), std::span(sound).last(framesOfNote)}) {
        CHECK(loudest(note.first(step)) > 0.05f);
        CHECK(loudest(note.last(3 * step)) == 0.0f);
    }
}

TEST_CASE("each Play out of silence sounds the same through a crusher")
{
    constexpr Crusher shaky{.jitter = CrusherJitter{70}, .cleanBass = CrusherBass{100}};
    Song song = notesThrough(shaky);
    SUBCASE("in the rack") {}
    SUBCASE("on Master") { song = onMaster(song, shaky); }
    Playing playing(song);
    playing.play();
    const Sound first = playing.record(2 * step);
    playing.record(1234);
    playing.player.stop();
    playing.record(4 * step);
    REQUIRE(playing.player.isSilent());
    CHECK(playing.player.isAtRest());
    playing.play();
    CHECK(playing.record(2 * step) == first);
}

TEST_CASE("a track goes through a crusher in the order of the places, and before all echoes")
{
    Song song = notesWithRests(Crusher{.volume = CrusherVolume{CrusherVolume::lowest}});
    song.effects[0] = Delay{.left = EchoSteps{4}, .right = EchoSteps{4}, .volume = Volume{100}};
    song.tracks[0].sends[0] = Volume{100};
    const auto firstEchoIn = [](const Song& heard) {
        const Sound sound = soundOf(heard, 5 * step);
        return loudest(std::span(sound).last(step));
    };
    Song plain = song;
    plain.effects[1] = NoEffect{};
    CHECK(firstEchoIn(song) < 0.5f * firstEchoIn(plain));
    const Sound echoFirst = soundOf(song, 6 * step);
    std::swap(song.effects[0], song.effects[1]);
    CHECK(soundOf(song, 6 * step) == echoFirst);

    song.effects[1] = TrackFilter{.cutoff = Cutoff{200}};
    const Sound filterLast = soundOf(song, step);
    std::swap(song.effects[0], song.effects[1]);
    CHECK(soundOf(song, step) != filterLast);
}

TEST_CASE("a slide of Rate or Bits sounds as if a hand took one value after the other that a person can choose")
{
    constexpr int stepsOfSlide = 8;
    std::string setting;
    double last = 0;
    std::function<Crusher(double)> after; // This share of the way.
    SUBCASE("Rate, evenly in octaves")
    {
        setting = "effect.2.crusher.rate_hz";
        last = 32000;
        after = [](double share) {
            return Crusher{.rate = CrusherRate{nearestCrusherHertz(2000 * std::pow(16, share))}};
        };
    }
    SUBCASE("Bits")
    {
        setting = "effect.2.crusher.bits";
        last = 2;
        after = [](double share) {
            return Crusher{.bits = CrusherBits{static_cast<int>(std::lround(12 - 10 * share))}};
        };
    }
    Song song = notesThrough(after(0));
    Playing hand(song);
    hand.play();
    Sound moved;
    for (int frame = 0; frame < stepsOfSlide * step;) {
        const int inStep = frame % step;
        const int count = std::min(framesPerSlide - inStep % framesPerSlide, step - inStep);
        song.effects[1] = after(static_cast<double>(frame) / (stepsOfSlide * step));
        hand.change(song);
        const Sound next = hand.record(count);
        moved.insert(moved.end(), next.begin(), next.end());
        frame += count;
    }
    song.effects[1] = after(0);
    REQUIRE(soundOf(song, stepsOfSlide * step) != moved);
    song.patterns[0].automation[{0, stepsOfSlide}] = {.changes = {{setting, last}}, .glide = true};
    CHECK(soundOf(song, stepsOfSlide * step) == moved);
}

TEST_CASE("a song with crushers sounds the same in blocks of any size while notes slide all their settings")
{
    Song song = notesThrough(rough);
    song.masterEffects[2] = Crusher{};
    song.tempo = Tempo{97};
    song.shuffle = Shuffle{37};
    auto& automation = song.patterns[0].automation;
    automation[{0, 1}].changes = {{"track.1.send_2", 40.0}, {"effect.2.crusher.rate_hz", 1500.0},
        {"effect.2.crusher.bits", 12.0}, {"master.effect.3.crusher.bits", 16.0}};
    automation[{0, 9}] = {.changes = {{"track.1.send_2", 100.0}, {"effect.2.crusher.rate_hz", 48000.0},
                              {"effect.2.crusher.bits", 16.0}, {"effect.2.crusher.tone", 10.0},
                              {"effect.2.crusher.jitter", 80.0}, {"master.effect.3.crusher.jitter", 100.0},
                              {"effect.2.crusher.volume", -9.5}, {"master.effect.3.crusher.rate_hz", 1200.0},
                              {"master.effect.3.crusher.bits", 2.0}, {"master.effect.3.crusher.tone", 100.0},
                              {"master.effect.3.crusher.volume", 3.5}},
        .glide = true};
    automation[{0, 13}].changes = {{"effect.2.crusher.on", std::string("off")}};
    const auto play = [&](int mostFrames) {
        Playing playing(song);
        playing.play();
        Sound sound = playing.record(16 * step + 1234, mostFrames);
        playing.player.stop();
        playing.player.sound(0, Note{});
        const Sound key = playing.record(4 * step, mostFrames);
        sound.insert(sound.end(), key.begin(), key.end());
        return sound;
    };
    const Sound sound = play(512);
    for (const int mostFrames : {64, 777, pattern})
        CHECK(play(mostFrames) == sound);
}
