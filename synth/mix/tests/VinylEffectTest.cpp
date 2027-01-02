#include "synth/engine/tests/AutomationRig.h"
#include "synth/mix/EffectChain.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>
#include <vector>

using namespace iconsequence;

namespace {

using Sound = std::vector<float>;

struct Record {
    explicit Record(int rate) : hz(rate), chain(rate, 512, 1) { chain.makeRoomFor(MasterPlaces{Vinyl{}}); }

    Sound play(Vinyl pedal, int frames, int frequency = 440, int block = 512)
    {
        Sound left(static_cast<std::size_t>(frames)), right(left.size());
        for (int frame = 0; frame < frames; ++frame)
            left[frame] = 0.4f * static_cast<float>(std::sin(2 * std::numbers::pi * frequency * (position++ + 0.5) / hz));
        const auto wanted = chainOf(MasterPlaces{pedal});
        const auto before = allocationsOnThisThread();
        for (int start = 0; start < frames; start += block)
            chain.letThrough(StereoBlock{left, right}.part(start, std::min(block, frames - start)), wanted, 6000);
        CHECK(allocationsOnThisThread() == before);
        other = std::move(right);
        return left;
    }

    int hz;
    int position = 0;
    EffectChain chain;
    Sound other;
};

int cycles(const Sound& sound, int start, int count)
{
    int rises = 0;
    for (int i = start + 1; i < start + count; ++i)
        if (sound[i - 1] <= 0 && sound[i] > 0)
            ++rises;
    return rises;
}

constexpr Vinyl clean{.year = VinylYear{1990}, .wear = VinylWear{0}, .crackle = VinylCrackle{0},
    .warp = VinylWarp{0}, .noise = VinylNoise{0}};

} // namespace

TEST_CASE("Vinyl narrows old records and softens worn highs")
{
    for (int rate : {44100, 48000, 96000, 192000}) {
        CAPTURE(rate);
        Record modern(rate), old(rate), worn(rate);
        const auto bright = modern.play(clean, rate / 4, 10000);
        Vinyl pedal = clean;
        pedal.year = VinylYear{1920};
        const auto shellac = old.play(pedal, rate / 4, 10000);
        CHECK(shellac == old.other);
        CHECK(loudestSample(shellac) < 0.5f * loudestSample(bright));
        pedal = clean;
        pedal.wear = VinylWear{100};
        CHECK(loudestSample(worn.play(pedal, rate / 4, 10000)) < 0.75f * loudestSample(bright));
        CHECK(loudestSample(worn.other) > loudestSample(modern.other));
    }
}

TEST_CASE("Vinyl surface sounds repeat across block sizes and die away completely")
{
    Vinyl pedal = clean;
    SUBCASE("crackle") { pedal.crackle = VinylCrackle{100}; }
    SUBCASE("noise") { pedal.noise = VinylNoise{100}; }
    Record one(48000), two(48000), quiet(48000);
    const Sound played = one.play(pedal, 48000);
    CHECK(played != quiet.play(clean, 48000));
    CHECK(played == two.play(pedal, 48000, 440, 73));
    one.play(pedal, 24000, 0);
    CHECK(one.chain.isSilent());
    CHECK(one.chain.isAtRest());
    CHECK(loudestSample(one.play(pedal, 4800, 0)) == 0);
}

TEST_CASE("Vinyl keeps the same surface position across a dry passage")
{
    Record dry(48000), wet(48000);
    Vinyl pedal;
    pedal.mix = VinylMix{0};
    const Sound plain = dry.play(pedal, 3400);
    CHECK(plain == Record(48000).play(Vinyl{.isOn = false}, 3400));
    wet.play(Vinyl{}, 3400, 0);
    dry.play(Vinyl{}, 5000, 0);
    wet.play(Vinyl{}, 5000, 0);
    CHECK(dry.play(Vinyl{}, 4800) == wet.play(Vinyl{}, 4800));
}

TEST_CASE("Vinyl Warp varies pitch each revolution")
{
    Vinyl pedal = clean;
    pedal.warp = VinylWarp{100};
    Record record(48000);
    const auto sound = record.play(pedal, 96000, 1000);
    const int slow = cycles(sound, 4800, 12000);
    const int fast = cycles(sound, 48000, 12000);
    CHECK(std::abs(fast - slow) >= 2);
}

TEST_CASE("Vinyl Stop lowers pitch to silence and spins back up")
{
    for (int rate : {44100, 48000, 96000, 192000}) {
        CAPTURE(rate);
        Record record(rate);
        Vinyl pedal = clean;
        record.play(pedal, rate / 4);
        pedal.stop = true;
        const Sound down = record.play(pedal, rate);
        CHECK(cycles(down, rate / 10, rate / 10) > 30);
        CHECK(cycles(down, rate / 2, rate / 10) < 20);
        CHECK(loudestSample(std::span(down).last(rate / 10)) == 0);
        pedal.stop = false;
        const Sound up = record.play(pedal, rate);
        CHECK(cycles(up, rate / 10, rate / 10) < 20);
        CHECK(cycles(up, rate / 10, rate / 10) > 1);
        CHECK(cycles(up, rate * 9 / 10, rate / 10) >= 43);
    }
}

TEST_CASE("Vinyl Stop switches on the step and releases on a fresh Play")
{
    using namespace iconsequence::test;
    Song song = ringingSong();
    song.masterEffects[0] = Vinyl{};
    Song stopped = song;
    std::get<Vinyl>(stopped.masterEffects[0]).stop = true;
    Song automated = song;
    automated.patterns[0].automation[{3, 4}].changes = {{"master.effect.1.vinyl.stop", "on"}};
    Recorder live;
    live.player->play({0, 0});
    live.record(*playable(song), 4 * framesInStep);
    live.record(*playable(stopped), 10 * framesInStep);
    Recorder notes;
    const auto prepared = playable(automated);
    notes.player->play({0, 0});
    notes.record(*prepared, live.frames());
    CHECK(isSame(live.sound, notes.sound));
    CHECK(loudestSample(std::span(notes.sound).last(framesInStep)) == 0);
    notes.player->stop();
    notes.record(*prepared, 16 * framesInStep);
    CHECK(notes.player->isAtRest());
    notes.player->play({0, 0});
    notes.record(*prepared, 2 * framesInStep);
    CHECK(loudestSample(std::span(notes.sound).last(4 * framesInStep)) > 0.01f);
}

TEST_CASE("Vinyl sliders glide while Stop waits for its step")
{
    using namespace iconsequence::test;
    Song song = ringingSong();
    song.masterEffects[0] = Vinyl{};
    auto& notes = song.patterns.front().automation;
    notes[{0, 0}].changes = {{"master.effect.1.vinyl.stop", "off"}, {"master.effect.1.vinyl.year", 1920.0}};
    auto& target = notes[{0, 8}];
    target.glide = true;
    target.changes = {{"master.effect.1.vinyl.stop", "on"}, {"master.effect.1.vinyl.year", 1990.0}};
    for (const auto* slider : {"mix", "wear", "noise", "crackle", "warp"}) {
        const auto name = std::string("master.effect.1.vinyl.") + slider;
        notes[{0, 0}].changes[name] = 0.0;
        target.changes[name] = 100.0;
    }
    const std::vector<InstrumentSound> sounds(song.instruments.begin(), song.instruments.end());
    const auto slides = SongAutomation::slidesOf(song, sounds);
    REQUIRE(slides.size() == 6);
    for (const auto& slide : slides) {
        const auto name = automated::nameOf(slide.control);
        const float middle = name.setting == "year" ? 1955.0f : 50.0f;
        CHECK(slide.valueAt(0.5 * static_cast<double>(slide.begins + slide.ends)) == doctest::Approx(middle));
    }
}

TEST_CASE("Vinyl Stop finishes braking while Master Mix is dry")
{
    Record record(48000);
    Vinyl pedal = clean;
    pedal.mix = VinylMix{0};
    pedal.stop = true;
    record.play(pedal, 48000);
    pedal.mix = VinylMix{100};
    const auto wet = record.play(pedal, 12000);
    CHECK(loudestSample(std::span(wet).last(6000)) == 0);
}
