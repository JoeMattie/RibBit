// Nothing that happens to the effects may click, neither at once nor in the echoes that follow. The limit of -50 dBFS
// comes from "Measuring clicks" in docs/spec/synth-proposal.md.

#include "core/edit/MoveEffect.h"
#include "core/model/Racks.h"
#include "tests/clicks/Turn.h"
#include "tests/sound/Measuring.h"
#include "tests/sound/Tape.h"
#include "tests/sound/ThreadCheck.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double limit = -50;
constexpr double stepSeconds = 0.125; // At 120 beats per minute.
constexpr Delay usual{.left = EchoSteps{1},
    .right = EchoSteps{2},
    .repeats = Repeats{60},
    .highCut = HighCut{HighCut::highest}};

Song songWithEchoes()
{
    Song song = songWith({sine({{"release", 100.0}})});
    song.tracks[0].sends[0] = Volume{100};
    song.effects[0] = usual;
    return song;
}

Change edit(const std::function<void(Song&)>& change)
{
    return [=](Tape& tape) {
        Song song = tape.song;
        change(song);
        tape.change(song);
    };
}

Change turnDelay(const std::function<void(Delay&)>& change)
{
    return edit([=](Song& song) {
        Delay delay = usual;
        change(delay);
        song.effects[0] = delay;
    });
}

/// The loudest samples above 8 kHz.
struct Highs {
    double all = 0;  ///< From just before the change to the end.
    double held = 0; ///< A quarter of a second of the note alone, before the change or at the end.
};

/// This happens while a sine is held and its echoes sound. Each change comes a little later in every run, so at other
/// places in the wave.
Highs highsAround(const Song& song, const Change& change, int pitch, bool songPlays = false)
{
    Highs highs;
    const int runs = IS_THREAD_CHECK ? 1 : 6;
    for (int run = 0; run < runs; ++run) {
        Tape tape(song);
        if (songPlays)
            tape.player.play(startOfSong(song));
        tape.player.sound(0, {.pitch = Pitch{pitch}});
        tape.record(tape.framesIn(5 * stepSeconds) + 17 * run);
        const auto from = static_cast<std::size_t>(tape.length() - tape.framesIn(0.005));
        change(tape);
        tape.recordSeconds(5 * stepSeconds);
        const auto until = static_cast<std::size_t>(tape.length() - tape.framesIn(0.01));
        const auto quarter = static_cast<std::size_t>(tape.framesIn(2 * stepSeconds));
        for (const std::vector<float>* side : {&tape.left, &tape.right}) {
            const std::vector<double> rest = above8kHz(*side, tape.sampleRate);
            const auto loudestIn = [&](std::size_t start, std::size_t end) {
                double loudest = 0;
                for (std::size_t frame = start; frame < end; ++frame)
                    loudest = std::max(loudest, std::abs(rest[frame]));
                return loudest;
            };
            highs.all = std::max(highs.all, loudestIn(from, until));
            highs.held = std::max({highs.held, loudestIn(from - quarter, from), loudestIn(until - quarter, until)});
        }
    }
    return highs;
}

/// In dBFS.
double worstClick(const Song& song, const Change& change, int pitch, bool songPlays = false)
{
    return decibels(highsAround(song, change, pitch, songPlays).all);
}

/// In dB. A setting of a Fuzz slides, and on the way a note can have a few more overtones than at both ends. On top of
/// overtones of -46 dBFS, this is less than -60 dBFS.
constexpr double mostAboveFuzz = 1;

/// The overtones of a Fuzz can be louder than the limit while nothing happens. So this is how far a change stands above
/// the limit or, when they are louder, above those of the note before the change and long after it. In dB.
double clickAboveFuzz(const Song& song, const Change& change, int pitch)
{
    const Highs highs = highsAround(song, change, pitch);
    return decibels(highs.all) - std::max(limit, decibels(highs.held));
}

struct Named {
    std::string name;
    Change change;
};

} // namespace

TEST_CASE("nothing that happens to a delay clicks, at once or in its echoes")
{
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"send to 0", edit([](Song& song) { song.tracks[0].sends[0] = Volume{0}; })},
        {"send to another place", edit([](Song& song) {
             song.effects[1] = usual;
             song.tracks[0].sends[1] = Volume{100};
         })},
        {"longer time", turnDelay([](Delay& delay) { delay.left = EchoSteps{3}; })},
        {"shorter time", turnDelay([](Delay& delay) { delay.right = EchoSteps{1}; })},
        {"no repeats", turnDelay([](Delay& delay) { delay.repeats = Repeats{0}; })},
        {"high cut", turnDelay([](Delay& delay) { delay.highCut = HighCut{HighCut::lowest}; })},
        {"high cut and back", [](Tape& tape) {
             turnDelay([](Delay& delay) { delay.highCut = HighCut{HighCut::lowest}; })(tape);
             tape.recordSeconds(stepSeconds);
             turnDelay([](Delay&) {})(tape);
         }},
        {"volume", turnDelay([](Delay& delay) { delay.volume = Volume{0}; })},
        {"duck", turnDelay([](Delay& delay) { delay.duck = DuckAmount{100}; })},
        {"duck and back", [](Tape& tape) {
             turnDelay([](Delay& delay) { delay.duck = DuckAmount{100}; })(tape);
             tape.recordSeconds(stepSeconds);
             turnDelay([](Delay&) {})(tape);
         }},
        {"duck and taken out", [](Tape& tape) {
             turnDelay([](Delay& delay) { delay.duck = DuckAmount{50}; })(tape);
             tape.recordSeconds(stepSeconds);
             edit([](Song& song) { song.effects[0] = NoEffect{}; })(tape);
         }},
        {"ping-pong", turnDelay([](Delay& delay) { delay.pingPong = true; })},
        {"ping-pong and back", [](Tape& tape) {
             turnDelay([](Delay& delay) { delay.pingPong = true; })(tape);
             tape.recordSeconds(stepSeconds);
             turnDelay([](Delay&) {})(tape);
         }},
        {"off", turnDelay([](Delay& delay) { delay.isOn = false; })},
        {"off and on", [](Tape& tape) {
             turnDelay([](Delay& delay) { delay.isOn = false; })(tape);
             tape.recordSeconds(stepSeconds);
             turnDelay([](Delay&) {})(tape);
         }},
        {"taken out", edit([](Song& song) { song.effects[0] = NoEffect{}; })},
        {"taken out and back", [](Tape& tape) {
             edit([](Song& song) { song.effects[0] = NoEffect{}; })(tape);
             tape.recordSeconds(0.002);
             edit([](Song& song) { song.effects[0] = usual; })(tape);
         }},
        {"tempo", edit([](Song& song) { song.tempo = Tempo{93}; })},
        {"mute", edit([](Song& song) { song.tracks[0].mute = true; })},
        {"Play", [](Tape& tape) { tape.player.play(startOfSong(tape.song)); }},
        {"Play twice", [](Tape& tape) {
             tape.player.play(startOfSong(tape.song));
             tape.recordSeconds(0.001);
             tape.player.play(startOfSong(tape.song));
         }},
        {"another song", [](Tape& tape) {
             Song other = songWithEchoes();
             other.masterVolume = Volume{20};
             tape.change(other);
         }},
        {"a time that is dragged", [](Tape& tape) {
             for (const int steps : {2, 3, 4, 7, 16, 5, 1}) {
                 turnDelay([=](Delay& delay) { delay.left = delay.right = EchoSteps{steps}; })(tape);
                 tape.recordSeconds(0.011);
             }
         }},
    };
    for (const Named& each : all)
        for (const int pitch : {60, 108}) {
            CAPTURE(each.name);
            CAPTURE(pitch);
            CHECK(worstClick(songWithEchoes(), each.change, pitch) < limit);
        }
}

TEST_CASE("with Ping-pong, Repeats that jumps up from 0% does not click in the next echo on the other side")
{
    Delay delay = usual;
    delay.repeats = Repeats{0};
    delay.pingPong = true;
    Song song = songWithEchoes();
    song.effects[0] = delay;
    delay.repeats = Repeats{60};
    const Change more = edit([=](Song& changed) { changed.effects[0] = delay; });
    for (const int pitch : {60, 108}) {
        CAPTURE(pitch);
        CHECK(worstClick(song, more, pitch) < limit);
    }
}

TEST_CASE("Tape that comes on or goes off does not click, at once or in the echoes")
{
    // For as long as it is on, it rounds loud peaks. That gives a loud and very high note overtones above 8 kHz, which
    // are no click. So that note is soft here, and the limit for it as much lower.
    Song soft = songWithEchoes();
    soft.tracks[0].volume = Volume{8};
    const double softer = decibels(8.0 / TrackSettings{}.volume.value());
    const std::vector<Named> all{
        {"on", turnDelay([](Delay& delay) { delay.tape = TapeAmount{100}; })},
        {"on and off", [](Tape& tape) {
             turnDelay([](Delay& delay) { delay.tape = TapeAmount{100}; })(tape);
             tape.recordSeconds(stepSeconds);
             turnDelay([](Delay&) {})(tape);
         }},
    };
    for (const Named& each : all) {
        CAPTURE(each.name);
        CHECK(worstClick(songWithEchoes(), each.change, 60) < limit);
        CHECK(worstClick(soft, each.change, 108) < limit + softer);
    }
}

TEST_CASE("nothing that happens to a reverb clicks, at once or while it rings")
{
    constexpr Reverb room{.length = ReverbLength{1500}, .highCut = HighCut{HighCut::highest}};
    Song song = songWithEchoes();
    song.effects[0] = room;
    const auto turn = [&](const std::function<void(Reverb&)>& change) {
        return edit([=](Song& edited) {
            Reverb reverb = room;
            change(reverb);
            edited.effects[0] = reverb;
        });
    };
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"send to 0", edit([](Song& edited) { edited.tracks[0].sends[0] = Volume{0}; })},
        {"put in", edit([&](Song& edited) {
             edited.effects[1] = room;
             edited.tracks[0].sends[1] = Volume{100};
         })},
        {"longer", turn([](Reverb& reverb) { reverb.length = ReverbLength{5000}; })},
        {"shorter", turn([](Reverb& reverb) { reverb.length = ReverbLength{200}; })},
        {"gap", turn([](Reverb& reverb) { reverb.gap = ReverbGap{100}; })},
        {"gap sync", turn([](Reverb& reverb) { reverb.gapSync = true; })},
        {"another tempo with gap sync", [&](Tape& tape) {
             turn([](Reverb& reverb) { reverb.gapSync = true; })(tape);
             tape.recordSeconds(stepSeconds);
             tape.song.tempo = Tempo{200};
             turn([](Reverb& reverb) { reverb.gapSync = true; })(tape);
         }},
        {"low cut", turn([](Reverb& reverb) { reverb.lowCut = LowCut{LowCut::highest}; })},
        {"high cut", turn([](Reverb& reverb) { reverb.highCut = HighCut{HighCut::lowest}; })},
        {"volume", turn([](Reverb& reverb) { reverb.volume = Volume{0}; })},
        {"duck", turn([](Reverb& reverb) { reverb.duck = DuckAmount{100}; })},
        {"duck and back", [&](Tape& tape) {
             turn([](Reverb& reverb) { reverb.duck = DuckAmount{100}; })(tape);
             tape.recordSeconds(stepSeconds);
             turn([](Reverb&) {})(tape);
         }},
        {"held", [](Tape& tape) { tape.player.add(SetFreeze{0, true}); }},
        {"held and let go", [](Tape& tape) {
             tape.player.add(SetFreeze{0, true});
             tape.recordSeconds(stepSeconds);
             tape.player.add(SetFreeze{0, false});
         }},
        {"held and Stop", [](Tape& tape) {
             tape.player.add(SetFreeze{0, true});
             tape.recordSeconds(stepSeconds);
             tape.player.stop();
         }},
        {"taken out", edit([](Song& edited) { edited.effects[0] = NoEffect{}; })},
        {"off", turn([](Reverb& reverb) { reverb.isOn = false; })},
        {"off and on", [&](Tape& tape) {
             turn([](Reverb& reverb) { reverb.isOn = false; })(tape);
             tape.recordSeconds(0.002);
             turn([](Reverb&) {})(tape);
         }},
        {"a delay instead", edit([](Song& edited) { edited.effects[0] = usual; })},
        {"Play", [](Tape& tape) { tape.player.play(startOfSong(tape.song)); }},
        {"another song", [&](Tape& tape) {
             Song other = song;
             other.identity = Identity();
             other.masterVolume = Volume{20};
             tape.change(other);
         }},
        {"a length that is dragged", [&](Tape& tape) {
             for (const int milliseconds : {1600, 2000, 2700, 4000, 3100, 900, 300}) {
                 turn([=](Reverb& reverb) { reverb.length = ReverbLength{milliseconds}; })(tape);
                 tape.recordSeconds(0.011);
             }
         }},
    };
    for (const Named& each : all)
        for (const int pitch : {60, 108}) {
            CAPTURE(each.name);
            CAPTURE(pitch);
            CHECK(worstClick(song, each.change, pitch) < limit);
        }
}

TEST_CASE("Shimmer does not click when it comes or goes")
{
    constexpr Reverb without{.length = ReverbLength{1500}, .highCut = HighCut{HighCut::highest}};
    Reverb bright = without;
    bright.shimmer = ShimmerAmount{100};
    for (const auto& [before, after] : {std::pair{without, bright}, std::pair{bright, without}}) {
        CAPTURE(after.shimmer.value());
        Song song = songWithEchoes();
        song.effects[0] = before;
        const Change change = edit([reverb = after](Song& edited) { edited.effects[0] = reverb; });
        CHECK(worstClick(song, change, 60) < limit); // The octave of a high note would count as a click itself.
    }
}

TEST_CASE("nothing clicks when a reverb that rings goes somewhere else, at once or in the echoes of it")
{
    constexpr Reverb room{.length = ReverbLength{1500}, .highCut = HighCut{HighCut::highest}};
    Song song = songWithEchoes();
    song.effects = {room, usual, usual, room};
    song.effectGoals[0] = ToEffect{1};
    const auto goes = [](std::size_t place, EffectGoal goal) {
        return edit([=](Song& edited) { edited.effectGoals[place] = goal; });
    };
    const auto takenOut = [](std::size_t place) {
        return edit([=](Song& edited) {
            edited.effects[place] = NoEffect{};
            edited.effectGoals = {};
        });
    };
    const auto turnRound = [](Tape& tape) {
        edit([](Song& edited) { edited.effectGoals = {ToMaster{}, ToEffect{0}}; })(tape);
    };
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"to Master", goes(0, ToMaster{})},
        {"to another delay", goes(0, ToEffect{2})},
        {"the delay into another one", goes(1, ToEffect{2})},
        {"the delay into another reverb", goes(1, ToEffect{3})},
        {"to Master and back", [&](Tape& tape) {
             goes(0, ToMaster{})(tape);
             tape.recordSeconds(0.007);
             goes(0, ToEffect{1})(tape);
         }},
        {"the other way round", turnRound},
        {"the other way round and back", [&](Tape& tape) {
             turnRound(tape);
             tape.recordSeconds(0.007);
             edit([](Song& edited) { edited.effectGoals = {ToEffect{1}}; })(tape);
         }},
        {"to its own four tracks", goes(0, ToGroup{0})},
        {"to four other tracks", goes(0, ToGroup{2})},
        {"the delay to its own four tracks", goes(1, ToGroup{0})},
        {"to four tracks and back", [&](Tape& tape) {
             goes(0, ToGroup{0})(tape);
             tape.recordSeconds(0.007);
             goes(0, ToEffect{1})(tape);
         }},
        {"to four tracks that are muted", edit([](Song& edited) {
             edited.effectGoals[0] = ToGroup{2};
             edited.trackGroups[2].mute = true;
         })},
        {"the delay is off", edit([](Song& edited) { std::get<Delay>(edited.effects[1]).isOn = false; })},
        {"the delay is taken out", takenOut(1)},
        {"the reverb is taken out", takenOut(0)},
        {"Play", [](Tape& tape) { tape.player.play(startOfSong(tape.song)); }},
    };
    for (const Named& each : all)
        for (const int pitch : {60, 108}) {
            CAPTURE(each.name);
            CAPTURE(pitch);
            CHECK(worstClick(song, each.change, pitch) < limit);
        }
}

TEST_CASE("nothing clicks when a reverb rings in four tracks and it goes away, or they change")
{
    constexpr Reverb room{.length = ReverbLength{1500}, .highCut = HighCut{HighCut::highest}};
    Song song = songWithEchoes();
    song.effects = {room, usual, usual, room};
    song.trackGroups[0].volume = Volume{70};
    const auto toMaster = edit([](Song& edited) { edited.effectGoals = {}; });
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"to Master", toMaster},
        {"to Master and back", [&](Tape& tape) {
             toMaster(tape);
             tape.recordSeconds(0.007);
             edit([](Song& edited) { edited.effectGoals = {ToGroup{0}, ToGroup{0}}; })(tape);
         }},
        {"to four others", edit([](Song& edited) { edited.effectGoals = {ToGroup{1}, ToGroup{2}}; })},
        {"MUTE", edit([](Song& edited) { edited.trackGroups[0].mute = true; })},
        {"their volume", edit([](Song& edited) { edited.trackGroups[0].volume = Volume{20}; })},
        {"a filter there", edit([](Song& edited) { edited.trackGroups[0].effects[0] = TrackFilter{}; })},
        {"the reverb is taken out", edit([](Song& edited) {
             edited.effects[0] = NoEffect{};
             edited.effectGoals[0] = ToMaster{};
         })},
        {"Stop", [](Tape& tape) { tape.player.stop(); }},
        {"Play", [](Tape& tape) { tape.player.play(startOfSong(tape.song)); }},
    };
    song.effectGoals = {ToGroup{0}, ToGroup{0}};
    for (const Named& each : all)
        for (const int pitch : {60, 108}) {
            CAPTURE(each.name);
            CAPTURE(pitch);
            CHECK(worstClick(song, each.change, pitch) < limit);
        }
}

TEST_CASE("nothing clicks when an effect goes from Insert on Send, back, or becomes another one there")
{
    constexpr Reverb room{.length = ReverbLength{1500}, .highCut = HighCut{HighCut::highest}};
    constexpr TrackFilter dark{.cutoff = Cutoff{900}, .resonance = Resonance{0}};
    Song song = songWithEchoes();
    song.effects = {room, dark, TubeDrive{.drive = TubeDriveAmount{0}}};
    song.effectGoals[0] = ToEffect{1};
    song.effectsTurnedAround[1] = true;
    song.tracks[0].sends[1] = Volume{80};
    const auto onInsert = edit([](Song& edited) {
        edited.effectsTurnedAround = {};
        edited.effectGoals = {};
    });
    const auto intoTubeDrive = edit([](Song& edited) {
        edited.effectsTurnedAround[2] = true;
        edited.effectGoals[1] = ToEffect{2};
    });
    const auto becomes = [](const Effect& effect, bool isTurnedAround) {
        return edit([=](Song& edited) {
            edited.effects[1] = effect;
            edited.effectsTurnedAround[1] = isTurnedAround;
            edited.effectGoals = {};
        });
    };
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"on Insert", onInsert},
        {"on Insert and back", [&](Tape& tape) {
             const Song before = tape.song;
             onInsert(tape);
             tape.recordSeconds(0.007);
             tape.change(before);
         }},
        {"into a tube drive that comes on Send", intoTubeDrive},
        {"to its own four tracks", edit([](Song& edited) { edited.effectGoals[1] = ToGroup{0}; })},
        {"off", edit([](Song& edited) { std::get<TrackFilter>(edited.effects[1]).isOn = false; })},
        {"off and on", [](Tape& tape) {
             const Song before = tape.song;
             edit([](Song& edited) { std::get<TrackFilter>(edited.effects[1]).isOn = false; })(tape);
             tape.recordSeconds(0.007);
             tape.change(before);
         }},
        {"amount to 0", edit([](Song& edited) { edited.tracks[0].sends[1] = Volume{0}; })},
        {"another kind on Send", becomes(Compressor{}, true)},
        {"another kind on Insert", becomes(Compressor{}, false)},
        {"a delay", becomes(usual, false)},
        {"a reverb on Insert", becomes(room, true)},
        {"taken out", becomes(NoEffect{}, false)},
        {"Stop", [](Tape& tape) { tape.player.stop(); }},
        {"Play", [](Tape& tape) { tape.player.play(startOfSong(tape.song)); }},
        {"another song", [](Tape& tape) { tape.change(songWithEchoes()); }},
    };
    for (const Named& each : all)
        for (const int pitch : {60, 96}) {
            CAPTURE(each.name);
            CAPTURE(pitch);
            CHECK(worstClick(song, each.change, pitch) < limit);
        }
    // With Drive on, its own overtones stay below 8 kHz only on low notes, as in the tube drive test below.
    song.effects[2] = TubeDrive{};
    for (const int pitch : {36, 48}) {
        CAPTURE(pitch);
        CHECK(worstClick(song, intoTubeDrive, pitch) < limit);
    }
}

TEST_CASE("nothing that happens to a delay and a reverb on Insert clicks, also in what comes after them")
{
    constexpr Reverb room{.length = ReverbLength{1500}, .highCut = HighCut{HighCut::highest}};
    Song song = songWithEchoes();
    song.effects = {usual, room, TrackFilter{.cutoff = Cutoff{2000}, .resonance = Resonance{0}}};
    song.effectsTurnedAround = {true, true};
    song.tracks[0].sends[1] = Volume{60};
    song.tracks[0].sends[2] = Volume{100};
    const auto onSend = edit([](Song& edited) { edited.effectsTurnedAround = {}; });
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"on Send", onSend},
        {"on Send and back", [&](Tape& tape) {
             const Song before = tape.song;
             onSend(tape);
             tape.recordSeconds(0.007);
             tape.change(before);
         }},
        {"off", edit([](Song& edited) { std::get<Delay>(edited.effects[0]).isOn = false; })},
        {"off and on", [](Tape& tape) {
             const Song before = tape.song;
             edit([](Song& edited) { std::get<Reverb>(edited.effects[1]).isOn = false; })(tape);
             tape.recordSeconds(0.007);
             tape.change(before);
         }},
        {"amounts to 0", edit([](Song& edited) { edited.tracks[0].sends[0] = edited.tracks[0].sends[1] = Volume{0}; })},
        {"another track", edit([](Song& edited) { edited.tracks[1].sends[0] = Volume{100}; })},
        {"the two change places", edit([](Song& edited) { std::swap(edited.effects[0], edited.effects[1]); })},
        {"taken out", edit([](Song& edited) {
             edited.effects[0] = NoEffect{};
             edited.effectsTurnedAround[0] = false;
         })},
        {"MUTE of their four tracks", edit([](Song& edited) { edited.trackGroups[0].mute = true; })},
        {"Stop", [](Tape& tape) { tape.player.stop(); }},
        {"Play", [](Tape& tape) { tape.player.play(startOfSong(tape.song)); }},
        {"another song", [](Tape& tape) { tape.change(songWithEchoes()); }},
    };
    for (const Named& each : all)
        for (const int pitch : {60, 96}) {
            CAPTURE(each.name);
            CAPTURE(pitch);
            CHECK(worstClick(song, each.change, pitch) < limit);
        }
}

TEST_CASE("nothing that happens to an EQ clicks")
{
    const auto eqWith = [](EqBand first, EqBand third) {
        Eq eq;
        eq.bands[0] = first;
        eq.bands[2] = third;
        return eq;
    };
    constexpr EqBand noLows{.type = EqBand::Type::highPass, .frequency = EqFrequency{200}, .q = EqQ{7}};
    constexpr EqBand louder{.frequency = EqFrequency{800}, .gain = EqGain{12}, .q = EqQ{20}};
    const Eq usualEq = eqWith(noLows, louder);
    Song song = songWithEchoes();
    song.effects[1] = usualEq;
    song.tracks[0].sends[1] = Volume{100};
    const auto turnTo = [](const Eq& eq) { return edit([=](Song& edited) { edited.effects[1] = eq; }); };
    const auto withThird = [&](EqFrequency frequency, EqGain gain, EqQ q) {
        return turnTo(eqWith(noLows, {.frequency = frequency, .gain = gain, .q = q}));
    };
    Eq off = usualEq;
    off.isOn = false;
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"amount to 0", edit([](Song& edited) { edited.tracks[0].sends[1] = Volume{0}; })},
        {"another one put in", edit([&](Song& edited) {
             edited.effects[2] = usualEq;
             edited.tracks[0].sends[2] = Volume{100};
         })},
        {"low shelf", turnTo(eqWith({.type = EqBand::Type::lowShelf, .gain = EqGain{EqGain::highest}}, louder))},
        {"high shelf", turnTo(eqWith({.type = EqBand::Type::highShelf, .gain = EqGain{EqGain::lowest}}, louder))},
        {"low pass", turnTo(eqWith({.type = EqBand::Type::lowPass, .frequency = EqFrequency{400}}, louder))},
        {"band pass", turnTo(eqWith({.type = EqBand::Type::bandPass, .frequency = EqFrequency{400}}, louder))},
        {"shelf with a hill", turnTo(eqWith({.type = EqBand::Type::lowShelf,
                                                .frequency = EqFrequency{200},
                                                .gain = EqGain{24},
                                                .shift = EqShift{EqShift::highest}},
                                  louder))},
        {"steep high pass", turnTo(eqWith({.type = EqBand::Type::highPass,
                                              .frequency = EqFrequency{200},
                                              .q = EqQ{7},
                                              .slope = EqBand::Slope::of48},
                                louder))},
        {"steep band pass", turnTo(eqWith({.type = EqBand::Type::bandPass, .slope = EqBand::Slope::of36}, louder))},
        {"middle", turnTo(eqWith(noLows, {.frequency = EqFrequency{800}, .gain = EqGain{12}, .q = EqQ{20}, .part = EqBand::Part::middle}))},
        {"sides", turnTo(eqWith(noLows, {.frequency = EqFrequency{800}, .gain = EqGain{12}, .q = EqQ{20}, .part = EqBand::Part::sides}))},
        {"threshold on", turnTo(eqWith(noLows, {.frequency = EqFrequency{800}, .gain = EqGain{12}, .q = EqQ{20}, .threshold = EqThreshold{-20}}))},
        {"one band off", turnTo(eqWith({.type = EqBand::Type::off}, louder))},
        {"every band another", turnTo(eqWith({.type = EqBand::Type::off}, {.type = EqBand::Type::bandPass}))},
        {"bell", turnTo(eqWith({.frequency = EqFrequency{200}, .gain = EqGain{EqGain::lowest}}, louder))},
        {"frequency up", withThird(EqFrequency{EqFrequency::highest}, EqGain{12}, EqQ{20})},
        {"frequency down", withThird(EqFrequency{EqFrequency::lowest}, EqGain{12}, EqQ{20})},
        {"gain down", withThird(EqFrequency{800}, EqGain{EqGain::lowest}, EqQ{20})},
        {"narrower", withThird(EqFrequency{800}, EqGain{12}, EqQ{EqQ::highest})},
        {"all at 0 dB", turnTo(Eq{})},
        {"taken out", edit([](Song& edited) { edited.effects[1] = NoEffect{}; })},
        {"off and on", [&](Tape& tape) {
             turnTo(off)(tape);
             tape.recordSeconds(0.002);
             turnTo(usualEq)(tape);
         }},
        {"a filter instead", edit([](Song& edited) { edited.effects[1] = TrackFilter{.cutoff = Cutoff{400}}; })},
        {"a delay instead", edit([](Song& edited) { edited.effects[1] = usual; })},
        {"instead of the delay", edit([&](Song& edited) { edited.effects[0] = usualEq; })},
        {"Play", [](Tape& tape) { tape.player.play(startOfSong(tape.song)); }},
        {"another song without an EQ", [](Tape& tape) {
             Song other = songWithEchoes();
             other.identity = Identity();
             tape.change(other);
         }},
    };
    for (const Named& each : all)
        for (const int pitch : {60, 108}) {
            CAPTURE(each.name);
            CAPTURE(pitch);
            CHECK(worstClick(song, each.change, pitch) < limit);
        }
}

// The way into a reverb is what its shortest round leaves of the Gap. So with a long Gap, it moves when Length does.
TEST_CASE("a new Length of a reverb does not click with a long Gap either")
{
    for (const int gap : {100, 250}) {
        Song song = songWithEchoes();
        song.effects[0] =
            Reverb{.length = ReverbLength{1500}, .gap = ReverbGap{gap}, .highCut = HighCut{HighCut::highest}};
        const auto turnTo = [](int milliseconds) {
            return edit([=](Song& edited) {
                std::get<Reverb>(edited.effects[0]).length = ReverbLength{milliseconds};
            });
        };
        const std::vector<Named> all{
            {"longer", turnTo(5000)},
            {"shorter", turnTo(200)},
            {"dragged", [&](Tape& tape) {
                 for (const int milliseconds : {1600, 2000, 2700, 4000, 3100, 900, 300}) {
                     turnTo(milliseconds)(tape);
                     tape.recordSeconds(0.011);
                 }
             }},
        };
        for (const Named& each : all)
            for (const int pitch : {60, 108}) {
                CAPTURE(gap);
                CAPTURE(each.name);
                CAPTURE(pitch);
                CHECK(worstClick(song, each.change, pitch) < limit);
            }
    }
}

TEST_CASE("nothing that happens to a compressor clicks")
{
    constexpr Compressor strong{
        .threshold = CompressorThreshold{-30}, .attack = CompressorAttack{1}, .gain = CompressorGain{12}};
    Song song = songWithEchoes();
    song.effects[1] = strong;
    song.tracks[0].sends[1] = Volume{100};
    const auto turn = [&](const std::function<void(Compressor&)>& change) {
        return edit([=](Song& edited) {
            Compressor compressor = strong;
            change(compressor);
            edited.effects[1] = compressor;
        });
    };
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"amount to 0", edit([](Song& edited) { edited.tracks[0].sends[1] = Volume{0}; })},
        {"another one put in", edit([&](Song& edited) {
             edited.effects[2] = strong;
             edited.tracks[0].sends[2] = Volume{100};
         })},
        {"threshold up", turn([](Compressor& compressor) { compressor.threshold = CompressorThreshold{0}; })},
        {"ratio down", turn([](Compressor& compressor) { compressor.ratio = CompressorRatio{2}; })},
        {"ratio up", turn([](Compressor& compressor) { compressor.ratio = CompressorRatio{40}; })},
        {"gain", turn([](Compressor& compressor) { compressor.gain = CompressorGain{0}; })},
        {"release", turn([](Compressor& compressor) { compressor.release = CompressorRelease{20}; })},
        {"mix", turn([](Compressor& compressor) { compressor.mix = CompressorMix{0}; })},
        {"sidechain", turn([](Compressor& compressor) { compressor.sidechain = CompressorSidechain{16}; })},
        {"sidechain and back", [&](Tape& tape) {
             turn([](Compressor& compressor) { compressor.sidechain = CompressorSidechain{16}; })(tape);
             tape.recordSeconds(stepSeconds);
             turn([](Compressor&) {})(tape);
         }},
        {"bass cut on", turn([](Compressor& compressor) { compressor.bassCut = CompressorBassCut{500}; })},
        {"bass cut on, dragged and off", [&](Tape& tape) {
             for (const int hertz : {30, 80, 200, 500, 120, 40}) {
                 turn([=](Compressor& compressor) { compressor.bassCut = CompressorBassCut{hertz}; })(tape);
                 tape.recordSeconds(0.011);
             }
             turn([](Compressor&) {})(tape);
         }},
        {"auto gain on", turn([](Compressor& compressor) { compressor.autoGain = true; })},
        {"auto gain on, threshold and ratio dragged, then off", [&](Tape& tape) {
             turn([](Compressor& compressor) { compressor.autoGain = true; })(tape);
             tape.recordSeconds(0.03);
             for (const int db : {-36, -24, -12, 0, -28}) {
                 turn([=](Compressor& compressor) {
                     compressor.autoGain = true;
                     compressor.threshold = CompressorThreshold{db};
                     compressor.ratio = CompressorRatio{db < -20 ? 20 : 4};
                 })(tape);
                 tape.recordSeconds(0.011);
             }
             turn([](Compressor&) {})(tape);
         }},
        {"taken out", edit([](Song& edited) { edited.effects[1] = NoEffect{}; })},
        {"off and on", [&](Tape& tape) {
             turn([](Compressor& compressor) { compressor.isOn = false; })(tape);
             tape.recordSeconds(0.002);
             turn([](Compressor&) {})(tape);
         }},
        {"a filter instead", edit([](Song& edited) { edited.effects[1] = TrackFilter{.cutoff = Cutoff{400}}; })},
        {"a delay instead", edit([](Song& edited) { edited.effects[1] = usual; })},
        {"instead of the delay", edit([&](Song& edited) { edited.effects[0] = strong; })},
        {"Play", [](Tape& tape) { tape.player.play(startOfSong(tape.song)); }},
        {"another song without a compressor", [](Tape& tape) {
             Song other = songWithEchoes();
             other.identity = Identity();
             other.masterVolume = Volume{20};
             tape.change(other);
         }},
        {"another song after a quiet one", [](Tape& tape) {
             edit([](Song& edited) { edited.masterVolume = Volume{20}; })(tape);
             tape.recordSeconds(stepSeconds);
             Song other = songWithEchoes();
             other.identity = Identity();
             tape.change(other);
         }},
    };
    for (const Named& each : all)
        for (const int pitch : {60, 108}) {
            CAPTURE(each.name);
            CAPTURE(pitch);
            CHECK(worstClick(song, each.change, pitch) < limit);
        }
}

/// The filter takes away about as much as its Gain gives back, as for a person who uses it.
TEST_CASE("a new Gain of a filter does not click")
{
    Song song = songWithEchoes();
    const auto turn = [](int halves) {
        return edit([=](Song& edited) {
            edited.effects[1] =
                TrackFilter{.cutoff = Cutoff{60}, .resonance = Resonance{0}, .gain = FilterGain{halves}};
        });
    };
    song.effects[1] = TrackFilter{.cutoff = Cutoff{60}, .resonance = Resonance{0}, .gain = FilterGain{24}};
    song.tracks[0].sends[1] = Volume{100};
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"up", turn(FilterGain::highest)},
        {"down", turn(FilterGain::lowest)},
        {"dragged", [&](Tape& tape) {
             for (const int halves : {25, 30, 41, 48, 20, 3, 0, 24}) {
                 turn(halves)(tape);
                 tape.recordSeconds(0.011);
             }
         }},
    };
    for (const Named& each : all)
        for (const int pitch : {60, 108}) {
            CAPTURE(each.name);
            CAPTURE(pitch);
            CHECK(worstClick(song, each.change, pitch) < limit);
        }
}

/// Its own overtones do not count as clicks. So the notes are low, and next to nothing of these is left above 8 kHz.
TEST_CASE("nothing that happens to a tube drive clicks")
{
    constexpr TubeDrive dirty{.drive = TubeDriveAmount{60}, .tone = TubeDriveTone{40}};
    Song song = songWithEchoes();
    song.effects[1] = dirty;
    song.tracks[0].sends[1] = Volume{100};
    const auto turn = [&](const std::function<void(TubeDrive&)>& change) {
        return edit([=](Song& edited) {
            TubeDrive drive = dirty;
            change(drive);
            edited.effects[1] = drive;
        });
    };
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"amount to 0", edit([](Song& edited) { edited.tracks[0].sends[1] = Volume{0}; })},
        {"amount to 50", edit([](Song& edited) { edited.tracks[0].sends[1] = Volume{50}; })},
        {"another one put in", edit([&](Song& edited) {
             edited.effects[2] = dirty;
             edited.tracks[0].sends[2] = Volume{100};
         })},
        {"drive to 0", turn([](TubeDrive& drive) { drive.drive = TubeDriveAmount{0}; })},
        {"drive to 100", turn([](TubeDrive& drive) { drive.drive = TubeDriveAmount{100}; })},
        {"dark", turn([](TubeDrive& drive) { drive.tone = TubeDriveTone{0}; })},
        {"bright", turn([](TubeDrive& drive) { drive.tone = TubeDriveTone{100}; })},
        {"loud", turn([](TubeDrive& drive) { drive.volume = TubeDriveVolume{TubeDriveVolume::highest}; })},
        {"quiet", turn([](TubeDrive& drive) { drive.volume = TubeDriveVolume{TubeDriveVolume::lowest}; })},
        {"clean bass on", turn([](TubeDrive& drive) { drive.cleanBass = TubeDriveBass{150}; })},
        {"clean bass sweep", [&](Tape& tape) {
             turn([](TubeDrive& drive) { drive.cleanBass = TubeDriveBass{60}; })(tape);
             tape.recordSeconds(0.03);
             turn([](TubeDrive& drive) { drive.cleanBass = TubeDriveBass{500}; })(tape);
             tape.recordSeconds(0.03);
             turn([](TubeDrive& drive) { drive.cleanBass = std::nullopt; })(tape);
         }},
        {"mode to tape", turn([](TubeDrive& drive) { drive.mode = TubeDrive::Mode::tape; })},
        {"mode to transistor", turn([](TubeDrive& drive) { drive.mode = TubeDrive::Mode::transistor; })},
        {"mode cycle", [&](Tape& tape) {
             turn([](TubeDrive& drive) { drive.mode = TubeDrive::Mode::tape; })(tape);
             tape.recordSeconds(0.03);
             turn([](TubeDrive& drive) { drive.mode = TubeDrive::Mode::transistor; })(tape);
             tape.recordSeconds(0.03);
             turn([](TubeDrive& drive) { drive.mode = TubeDrive::Mode::tube; })(tape);
         }},
        {"dragged", [&](Tape& tape) {
             for (const int amount : {62, 70, 85, 100, 40, 5, 0, 30}) {
                 turn([=](TubeDrive& drive) { drive.drive = TubeDriveAmount{amount}; })(tape);
                 tape.recordSeconds(0.011);
             }
         }},
        {"taken out", edit([](Song& edited) { edited.effects[1] = NoEffect{}; })},
        {"off", turn([](TubeDrive& drive) { drive.isOn = false; })},
        {"off and on", [&](Tape& tape) {
             turn([](TubeDrive& drive) { drive.isOn = false; })(tape);
             tape.recordSeconds(0.002);
             turn([](TubeDrive&) {})(tape);
         }},
        {"a filter instead", edit([](Song& edited) { edited.effects[1] = TrackFilter{.cutoff = Cutoff{400}}; })},
        {"a delay instead", edit([](Song& edited) { edited.effects[1] = usual; })},
        {"instead of the delay", edit([&](Song& edited) { edited.effects[0] = dirty; })},
        {"Play", [](Tape& tape) { tape.player.play(startOfSong(tape.song)); }},
        {"another song without a tube drive", [](Tape& tape) {
             Song other = songWithEchoes();
             other.identity = Identity();
             other.masterVolume = Volume{20};
             tape.change(other);
         }},
    };
    for (const Named& each : all)
        for (const int pitch : {36, 48}) {
            CAPTURE(each.name);
            CAPTURE(pitch);
            CHECK(worstClick(song, each.change, pitch) < limit);
        }
}

/// With the notes of the test above, for the same reason.
TEST_CASE("nothing that happens to an amp clicks")
{
    constexpr Amp usualAmp{};
    Song song = songWithEchoes();
    song.effects[1] = usualAmp;
    song.tracks[0].sends[1] = Volume{100};
    const auto turn = [&](const std::function<void(Amp&)>& change) {
        return edit([=](Song& edited) {
            Amp amp = usualAmp;
            change(amp);
            edited.effects[1] = amp;
        });
    };
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"amount to 0", edit([](Song& edited) { edited.tracks[0].sends[1] = Volume{0}; })},
        {"amount to 50", edit([](Song& edited) { edited.tracks[0].sends[1] = Volume{50}; })},
        {"gain to 0", turn([](Amp& amp) { amp.gain = AmpGain{0}; })},
        {"gain to 100", turn([](Amp& amp) { amp.gain = AmpGain{100}; })},
        {"no bass", turn([](Amp& amp) { amp.bass = AmpBass{0}; })},
        {"all bass", turn([](Amp& amp) { amp.bass = AmpBass{100}; })},
        {"no mid", turn([](Amp& amp) { amp.mid = AmpMid{0}; })},
        {"all treble", turn([](Amp& amp) { amp.treble = AmpTreble{100}; })},
        {"loud", turn([](Amp& amp) { amp.volume = AmpVolume{AmpVolume::highest}; })},
        {"quiet", turn([](Amp& amp) { amp.volume = AmpVolume{AmpVolume::lowest}; })},
        {"box to wall", turn([](Amp& amp) { amp.box = Amp::Box::wall; })},
        {"box to direct", turn([](Amp& amp) { amp.box = Amp::Box::direct; })},
        {"box cycle", [&](Tape& tape) {
             for (const Amp::Box box : {Amp::Box::smallBox, Amp::Box::open, Amp::Box::wall, Amp::Box::direct, Amp::Box::standard}) {
                 turn([=](Amp& amp) { amp.box = box; })(tape);
                 tape.recordSeconds(0.03);
             }
         }},
        {"mic to near rim", turn([](Amp& amp) { amp.mic = Amp::Mic::nearRim; })},
        {"mic to far rim", turn([](Amp& amp) { amp.mic = Amp::Mic::farRim; })},
        {"mic cycle", [&](Tape& tape) {
             for (const Amp::Mic mic : {Amp::Mic::nearRim, Amp::Mic::farCenter, Amp::Mic::farRim, Amp::Mic::nearCenter}) {
                 turn([=](Amp& amp) { amp.mic = mic; })(tape);
                 tape.recordSeconds(0.03);
             }
         }},
        {"dragged", [&](Tape& tape) {
             for (const int gain : {62, 70, 85, 100, 40, 5, 0, 30}) {
                 turn([=](Amp& amp) { amp.gain = AmpGain{gain}; })(tape);
                 tape.recordSeconds(0.011);
             }
         }},
        {"taken out", edit([](Song& edited) { edited.effects[1] = NoEffect{}; })},
        {"off", turn([](Amp& amp) { amp.isOn = false; })},
        {"off and on", [&](Tape& tape) {
             turn([](Amp& amp) { amp.isOn = false; })(tape);
             tape.recordSeconds(0.002);
             turn([](Amp&) {})(tape);
         }},
        {"a tube drive instead", edit([](Song& edited) { edited.effects[1] = TubeDrive{}; })},
        {"a delay instead", edit([](Song& edited) { edited.effects[1] = usual; })},
        {"instead of the delay", edit([&](Song& edited) { edited.effects[0] = usualAmp; })},
        {"Play", [](Tape& tape) { tape.player.play(startOfSong(tape.song)); }},
        {"another song without an amp", [](Tape& tape) {
             Song other = songWithEchoes();
             other.identity = Identity();
             other.masterVolume = Volume{20};
             tape.change(other);
         }},
    };
    for (const Named& each : all)
        for (const int pitch : {36, 48}) {
            CAPTURE(each.name);
            CAPTURE(pitch);
            CHECK(worstClick(song, each.change, pitch) < limit);
        }
}

/// With notes as low as in the test above, for the same reason.
TEST_CASE("nothing that happens to a fuzz clicks")
{
    constexpr Fuzz usualFuzz{};
    Song song = songWithEchoes();
    song.effects[1] = usualFuzz;
    song.tracks[0].sends[1] = Volume{100};
    const auto turn = [&](const std::function<void(Fuzz&)>& change) {
        return edit([=](Song& edited) {
            Fuzz fuzz = usualFuzz;
            change(fuzz);
            edited.effects[1] = fuzz;
        });
    };
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"amount to 0", edit([](Song& edited) { edited.tracks[0].sends[1] = Volume{0}; })},
        {"amount to 50", edit([](Song& edited) { edited.tracks[0].sends[1] = Volume{50}; })},
        {"drive to 0", turn([](Fuzz& fuzz) { fuzz.drive = FuzzDrive{0}; })},
        {"drive to 100", turn([](Fuzz& fuzz) { fuzz.drive = FuzzDrive{100}; })},
        {"rough", turn([](Fuzz& fuzz) { fuzz.fuzz = FuzzAmount{40}; })},
        {"torn", turn([](Fuzz& fuzz) { fuzz.fuzz = FuzzAmount{100}; })},
        {"dark", turn([](Fuzz& fuzz) { fuzz.tone = FuzzTone{0}; })},
        {"bright", turn([](Fuzz& fuzz) { fuzz.tone = FuzzTone{100}; })},
        {"loud", turn([](Fuzz& fuzz) { fuzz.volume = FuzzVolume{24}; })},
        {"quiet", turn([](Fuzz& fuzz) { fuzz.volume = FuzzVolume{FuzzVolume::lowest}; })},
        {"octave on", turn([](Fuzz& fuzz) { fuzz.octave = FuzzOctave{80}; })},
        {"starve on", turn([](Fuzz& fuzz) { fuzz.starve = FuzzStarve{75}; })},
        {"starve sweep", [&](Tape& tape) {
             for (const int amount : {30, 75, 100, 0}) {
                 turn([=](Fuzz& fuzz) { fuzz.starve = FuzzStarve{amount}; })(tape);
                 tape.recordSeconds(0.025);
             }
         }},
        {"dragged", [&](Tape& tape) {
             for (const int drive : {62, 70, 30, 0, 5, 40, 85, 100}) {
                 turn([=](Fuzz& fuzz) { fuzz.drive = FuzzDrive{drive}; })(tape);
                 tape.recordSeconds(0.011);
             }
         }},
        {"taken out", edit([](Song& edited) { edited.effects[1] = NoEffect{}; })},
        {"off", turn([](Fuzz& fuzz) { fuzz.isOn = false; })},
        {"off and on", [&](Tape& tape) {
             turn([](Fuzz& fuzz) { fuzz.isOn = false; })(tape);
             tape.recordSeconds(0.002);
             turn([](Fuzz&) {})(tape);
         }},
        {"a tube drive instead", edit([](Song& edited) { edited.effects[1] = TubeDrive{}; })},
        {"a delay instead", edit([](Song& edited) { edited.effects[1] = usual; })},
        {"Play", [](Tape& tape) { tape.player.play(startOfSong(tape.song)); }},
        {"another song without a fuzz", [](Tape& tape) {
             Song other = songWithEchoes();
             other.identity = Identity();
             other.masterVolume = Volume{20};
             tape.change(other);
         }},
    };
    for (const Named& each : all)
        for (const int pitch : {36, 48}) {
            CAPTURE(each.name);
            CAPTURE(pitch);
            CHECK(clickAboveFuzz(song, each.change, pitch) < mostAboveFuzz);
        }
    // Only one of them here, and none before.
    const Change insteadOfDelay = edit([&](Song& edited) { edited.effects[0] = usualFuzz; });
    for (const int pitch : {36, 48}) {
        CAPTURE(pitch);
        CHECK(clickAboveFuzz(songWithEchoes(), insteadOfDelay, pitch) < mostAboveFuzz);
    }
    // Turning Octave and Starve back down to 0% also produces no click.
    Song activeOctave = song;
    activeOctave.effects[1] = Fuzz{.octave = FuzzOctave{100}};
    Song activeStarve = song;
    activeStarve.effects[1] = Fuzz{.starve = FuzzStarve{75}};
    for (const int pitch : {36, 48}) {
        CAPTURE(pitch);
        CHECK(clickAboveFuzz(activeOctave, turn([](Fuzz& fuzz) { fuzz.octave = FuzzOctave{0}; }), pitch)
            < mostAboveFuzz);
        CHECK(clickAboveFuzz(activeStarve, turn([](Fuzz& fuzz) { fuzz.starve = FuzzStarve{0}; }), pitch)
            < mostAboveFuzz);
    }
}

TEST_CASE("nothing that happens to a pumper clicks, and it does not click by itself")
{
    constexpr Pumper strong{.steps = PumperSteps{1},
        .depth = PumperDepth{100},
        .attack = PumperAttack{0},
        .release = PumperRelease{0},
        .shape = PumperShape{0}};
    Song song = songWithEchoes();
    song.effects[1] = strong;
    song.tracks[0].sends[1] = Volume{100};
    const auto turn = [&](const std::function<void(Pumper&)>& change) {
        return edit([=](Song& edited) {
            Pumper pumper = strong;
            change(pumper);
            edited.effects[1] = pumper;
        });
    };
    const Change play = [](Tape& tape) { tape.player.play(startOfSong(tape.song)); };
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"amount to 0", edit([](Song& edited) { edited.tracks[0].sends[1] = Volume{0}; })},
        {"another one put in", edit([&](Song& edited) {
             edited.effects[2] = strong;
             edited.tracks[0].sends[2] = Volume{100};
         })},
        {"depth", turn([](Pumper& pumper) { pumper.depth = PumperDepth{0}; })},
        {"attack", turn([](Pumper& pumper) { pumper.attack = PumperAttack{50}; })},
        {"hold", turn([](Pumper& pumper) { pumper.hold = PumperHold{50}; })},
        {"release", turn([](Pumper& pumper) { pumper.release = PumperRelease{100}; })},
        {"shape", turn([](Pumper& pumper) { pumper.shape = PumperShape{100}; })},
        {"shift", turn([](Pumper& pumper) { pumper.shift = PumperShift{-50}; })},
        {"longer than a round", turn([](Pumper& pumper) {
             pumper.attack = PumperAttack{50};
             pumper.hold = PumperHold{20};
             pumper.release = PumperRelease{100};
         })},
        {"speed", turn([](Pumper& pumper) { pumper.steps = PumperSteps{16}; })},
        {"a quarter of a step", turn([](Pumper& pumper) { pumper.steps = PumperSteps{1, 4}; })},
        {"without Sync", turn([](Pumper& pumper) { pumper.sync = false; })},
        {"bass only", turn([](Pumper& pumper) { pumper.bassOnly = PumperBass{500}; })},
        {"bass only at another frequency, and back", [&](Tape& tape) {
             for (const int hertz : {60, 500}) {
                 turn([=](Pumper& pumper) { pumper.bassOnly = PumperBass{hertz}; })(tape);
                 tape.recordSeconds(0.13);
             }
             turn([](Pumper&) {})(tape);
         }},
        {"sidechain", turn([](Pumper& pumper) { pumper.sidechain = Sidechain{1}; })},
        {"sidechain and back", [&](Tape& tape) {
             turn([](Pumper& pumper) { pumper.sidechain = Sidechain{1}; })(tape);
             tape.recordSeconds(0.13); // A duck of its note is on its way.
             turn([](Pumper&) {})(tape);
         }},
        {"custom curve and back", [&](Tape& tape) {
             turn([](Pumper& pumper) { pumper.customCurve = doublePumperCurve(); })(tape);
             tape.recordSeconds(0.08);
             turn([](Pumper& pumper) {
                 pumper.customCurve = makePumperCurve({{PumperCurveX{0}, PumperCurveY{100}},
                     {PumperCurveX{50}, PumperCurveY{0}}, {PumperCurveX{100}, PumperCurveY{100}}});
             })(tape);
             tape.recordSeconds(0.08);
             turn([](Pumper&) {})(tape);
         }},
        {"custom curve with sidechain", [&](Tape& tape) {
             turn([](Pumper& pumper) {
                 pumper.sidechain = Sidechain{1};
                 pumper.customCurve = doublePumperCurve();
             })(tape);
             tape.recordSeconds(0.13);
             turn([](Pumper&) {})(tape);
         }},
        {"taken out", edit([](Song& edited) { edited.effects[1] = NoEffect{}; })},
        {"off and on", [&](Tape& tape) {
             turn([](Pumper& pumper) { pumper.isOn = false; })(tape);
             tape.recordSeconds(0.002);
             turn([](Pumper&) {})(tape);
         }},
        {"a filter instead", edit([](Song& edited) { edited.effects[1] = TrackFilter{.cutoff = Cutoff{400}}; })},
        {"tempo", edit([](Song& edited) { edited.tempo = Tempo{93}; })},
        {"shuffle", edit([](Song& edited) { edited.shuffle = Shuffle{70}; })},
        {"a jump", [](Tape& tape) { tape.player.jumpTo({0, 11}); }},
        {"Play again", play},
        {"Stop", [](Tape& tape) { tape.player.stop(); }},
        {"another song without a pumper", [](Tape& tape) {
             Song other = songWithEchoes();
             other.identity = Identity();
             tape.change(other);
         }},
    };
    for (const int pitch : {60, 108}) {
        CAPTURE(pitch);
        for (const Named& each : all) {
            CAPTURE(each.name);
            CHECK(worstClick(song, each.change, pitch, true) < limit);
        }
        CHECK(worstClick(song, play, pitch) < limit);
    }
}

TEST_CASE("nothing that happens to a tremolo clicks, and it does not click by itself")
{
    constexpr Tremolo strong{
        .steps = TremoloSteps{1}, .depth = TremoloDepth{100}, .shape = TremoloShape{TremoloShape::highest}};
    bool isOnMaster = false;
    SUBCASE("in the rack") {}
    SUBCASE("on Master") { isOnMaster = true; }
    const auto placeIn = [=](Song& song) -> Effect& { return isOnMaster ? song.masterEffects[1] : song.effects[1]; };
    Song song = songWithEchoes();
    placeIn(song) = strong;
    song.tracks[0].sends[1] = Volume{100};
    const auto put = [&](const Effect& effect) { return edit([=](Song& edited) { placeIn(edited) = effect; }); };
    const auto turn = [&](const std::function<void(Tremolo&)>& change) {
        Tremolo tremolo = strong;
        change(tremolo);
        return put(tremolo);
    };
    const auto inTurn = [](const Change& first, double seconds, const Change& second) -> Change {
        return [=](Tape& tape) {
            first(tape);
            tape.recordSeconds(seconds);
            second(tape);
        };
    };
    const Change off = turn([](Tremolo& tremolo) { tremolo.isOn = false; });
    const Change stop = [](Tape& tape) { tape.player.stop(); };
    const Change play = [](Tape& tape) { tape.player.play(startOfSong(tape.song)); };
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"amount to 0", edit([](Song& edited) { edited.tracks[0].sends[1] = Volume{0}; })},
        {"depth", turn([](Tremolo& tremolo) { tremolo.depth = TremoloDepth{0}; })},
        {"shape", turn([](Tremolo& tremolo) { tremolo.shape = TremoloShape{0}; })},
        {"stereo", turn([](Tremolo& tremolo) { tremolo.stereo = TremoloStereo{100}; })},
        {"speed", turn([](Tremolo& tremolo) { tremolo.steps = TremoloSteps{7}; })},
        {"a quarter of a step", turn([](Tremolo& tremolo) { tremolo.steps = TremoloSteps{1, 4}; })},
        {"without Sync", turn([](Tremolo& tremolo) { tremolo.sync = false; })},
        {"steps on", turn([](Tremolo& tremolo) { tremolo.useSteps = true; })},
        {"steps on and off", [&](Tape& tape) {
             turn([](Tremolo& tremolo) { tremolo.useSteps = true; })(tape);
             tape.recordSeconds(0.05);
             turn([](Tremolo& tremolo) { tremolo.useSteps = false; })(tape);
         }},
        {"steps pattern length and levels", [&](Tape& tape) {
             turn([](Tremolo& tremolo) {
                 tremolo.useSteps = true;
                 tremolo.patternLength = TremoloPatternLength::of12;
                 tremolo.stereo = TremoloStereo{100};
             })(tape);
             tape.recordSeconds(0.05);
             turn([](Tremolo& tremolo) {
                 tremolo.useSteps = true;
                 tremolo.patternLength = TremoloPatternLength::of4;
                 tremolo.stepLevels[0] = TremoloStepLevel{0};
                 tremolo.stepLevels[1] = TremoloStepLevel{100};
                 tremolo.stereo = TremoloStereo{0};
             })(tape);
         }},
        {"taken out", put(NoEffect{})},
        {"off and on", inTurn(off, 0.002, put(strong))},
        {"off and on again later", inTurn(off, 0.05, put(strong))},
        {"a filter instead", put(TrackFilter{.cutoff = Cutoff{400}})},
        {"tempo", edit([](Song& edited) { edited.tempo = Tempo{93}; })},
        {"shuffle", edit([](Song& edited) { edited.shuffle = Shuffle{70}; })},
        {"a jump", [](Tape& tape) { tape.player.jumpTo({0, 11}); }},
        {"Play again", play},
        {"Stop", stop},
        {"another song without a tremolo", [](Tape& tape) {
             Song other = songWithEchoes();
             other.identity = Identity();
             tape.change(other);
         }},
    };
    for (const int pitch : {60, 108}) {
        CAPTURE(pitch);
        for (const Named& each : all) {
            CAPTURE(each.name);
            CHECK(worstClick(song, each.change, pitch, true) < limit);
            CHECK(worstClick(song, each.change, pitch) < limit); // While the song stands still.
        }
    }
}

/// Fewer bits and a lower rate are heard above 8 kHz all the time. With these, hardly anything is, so a click stands
/// out.
TEST_CASE("nothing that happens to a crusher clicks")
{
    constexpr Crusher nearlyClean{.bits = CrusherBits{12}, .rate = CrusherRate{32000}};
    bool isOnMaster = false;
    SUBCASE("in the rack") {}
    SUBCASE("on Master") { isOnMaster = true; }
    const auto placeIn = [=](Song& song) -> Effect& { return isOnMaster ? song.masterEffects[1] : song.effects[1]; };
    Song song = songWithEchoes();
    placeIn(song) = nearlyClean;
    song.tracks[0].sends[1] = Volume{100};
    const auto put = [&](const Effect& effect) { return edit([=](Song& edited) { placeIn(edited) = effect; }); };
    const auto turn = [&](const std::function<void(Crusher&)>& change) {
        Crusher crusher = nearlyClean;
        change(crusher);
        return put(crusher);
    };
    const auto inTurn = [](const Change& first, double seconds, const Change& second) -> Change {
        return [=](Tape& tape) {
            first(tape);
            tape.recordSeconds(seconds);
            second(tape);
        };
    };
    const Change off = turn([](Crusher& crusher) { crusher.isOn = false; });
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"amount to 0", edit([](Song& edited) { edited.tracks[0].sends[1] = Volume{0}; })},
        {"amount to 50", edit([](Song& edited) { edited.tracks[0].sends[1] = Volume{50}; })},
        {"another one put in", edit([&](Song& edited) {
             edited.effects[2] = nearlyClean;
             edited.masterEffects[2] = nearlyClean;
             edited.tracks[0].sends[2] = Volume{100};
         })},
        {"bits", turn([](Crusher& crusher) { crusher.bits = CrusherBits{11}; })},
        {"rate", turn([](Crusher& crusher) { crusher.rate = CrusherRate{40000}; })},
        {"nothing to crush any more", turn([](Crusher& crusher) {
             crusher.bits = CrusherBits{CrusherBits::highest};
             crusher.rate = CrusherRate{CrusherRate::highest};
         })},
        {"dark", turn([](Crusher& crusher) { crusher.tone = CrusherTone{0}; })},
        {"bright", turn([](Crusher& crusher) { crusher.tone = CrusherTone{100}; })},
        {"clean bass", turn([](Crusher& crusher) { crusher.cleanBass = CrusherBass{200}; })},
        {"loud", turn([](Crusher& crusher) { crusher.volume = CrusherVolume{12}; })}, // The limiter leaves this alone.
        {"quiet", turn([](Crusher& crusher) { crusher.volume = CrusherVolume{CrusherVolume::lowest}; })},
        {"taken out", put(NoEffect{})},
        {"off", off},
        {"off and on", inTurn(off, 0.002, put(nearlyClean))},
        {"off and on again later", inTurn(off, 0.05, put(nearlyClean))},
        {"a filter instead", put(TrackFilter{.cutoff = Cutoff{400}})},
        {"a delay instead", put(usual)},
        {"Play", [](Tape& tape) { tape.player.play(startOfSong(tape.song)); }},
        {"Stop", [](Tape& tape) { tape.player.stop(); }},
        {"another song without a crusher", [](Tape& tape) {
             Song other = songWithEchoes();
             other.identity = Identity();
             tape.change(other);
         }},
    };
    for (const int pitch : {48, 60}) {
        CAPTURE(pitch);
        for (const Named& each : all) {
            CAPTURE(each.name);
            CHECK(worstClick(song, each.change, pitch) < limit);
        }
        CHECK(worstClick(songWithEchoes(), put(nearlyClean), pitch) < limit);
    }
}

TEST_CASE("nothing that happens to a distortion clicks")
{
    constexpr Distortion gentle{.gain = DistortionGain{0}, .scoop = DistortionScoop{20}};
    bool isOnMaster = false;
    SUBCASE("in the rack") {}
    SUBCASE("on Master") { isOnMaster = true; }
    const auto placeIn = [=](Song& song) -> Effect& { return isOnMaster ? song.masterEffects[1] : song.effects[1]; };
    Song song = songWithEchoes();
    placeIn(song) = gentle;
    song.tracks[0].sends[1] = Volume{100};
    const auto put = [&](const Effect& effect) { return edit([=](Song& edited) { placeIn(edited) = effect; }); };
    const auto turn = [&](const std::function<void(Distortion&)>& change) {
        Distortion distortion = gentle;
        change(distortion);
        return put(distortion);
    };
    const auto inTurn = [](const Change& first, double seconds, const Change& second) -> Change {
        return [=](Tape& tape) {
            first(tape);
            tape.recordSeconds(seconds);
            second(tape);
        };
    };
    const Change off = turn([](Distortion& d) { d.isOn = false; });
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"amount to 0", edit([](Song& edited) { edited.tracks[0].sends[1] = Volume{0}; })},
        {"amount to 50", edit([](Song& edited) { edited.tracks[0].sends[1] = Volume{50}; })},
        {"gain up", turn([](Distortion& d) { d.gain = DistortionGain{10}; })},
        {"bass", turn([](Distortion& d) { d.bass = DistortionBass{80}; })},
        {"treble", turn([](Distortion& d) { d.treble = DistortionTreble{80}; })},
        {"scoop", turn([](Distortion& d) { d.scoop = DistortionScoop{-50}; })},
        {"sweet spot", turn([](Distortion& d) { d.sweetSpot = DistortionSweetSpot{1800}; })},
        {"magic up", turn([](Distortion& d) { d.magic = DistortionMagic{70}; })},
        {"magic full and shoot", turn([](Distortion& d) {
             d.magic = DistortionMagic{100};
             d.ball = Distortion::Ball::shoot;
         })},
        {"sync off and fast", turn([](Distortion& d) {
             d.magic = DistortionMagic{75};
             d.sync = false;
             d.speed = DistortionSpeed{80};
         })},
        {"speed steps", turn([](Distortion& d) {
             d.magic = DistortionMagic{75};
             d.steps = DistortionSteps{2};
         })},
        {"loud", turn([](Distortion& d) { d.volume = DistortionVolume{12}; })},
        {"quiet", turn([](Distortion& d) { d.volume = DistortionVolume{DistortionVolume::lowest}; })},
        {"taken out", put(NoEffect{})},
        {"off", off},
        {"off and on", inTurn(off, 0.002, put(gentle))},
        {"off and on again later", inTurn(off, 0.05, put(gentle))},
        {"a filter instead", put(TrackFilter{.cutoff = Cutoff{400}})},
        {"Play", [](Tape& tape) { tape.player.play(startOfSong(tape.song)); }},
        {"Stop", [](Tape& tape) { tape.player.stop(); }},
        {"another song without distortion", [](Tape& tape) {
             Song other = songWithEchoes();
             other.identity = Identity();
             tape.change(other);
         }},
    };
    for (const int pitch : {48, 60}) {
        CAPTURE(pitch);
        for (const Named& each : all) {
            CAPTURE(each.name);
            CHECK(worstClick(song, each.change, pitch) < limit);
        }
        CHECK(worstClick(songWithEchoes(), put(gentle), pitch) < limit);
    }
}

TEST_CASE("nothing that happens to a ring mod clicks")
{
    constexpr RingMod gentle{
        .frequency = RingModFrequency{110}, .wave = RingModWave{0}, .direction = RingMod::Direction::both, .mix = RingModMix{50}};
    bool isOnMaster = false;
    SUBCASE("in the rack") {}
    SUBCASE("on Master") { isOnMaster = true; }
    const auto placeIn = [=](Song& song) -> Effect& { return isOnMaster ? song.masterEffects[1] : song.effects[1]; };
    Song song = songWithEchoes();
    placeIn(song) = gentle;
    song.tracks[0].sends[1] = Volume{100};
    const auto put = [&](const Effect& effect) { return edit([=](Song& edited) { placeIn(edited) = effect; }); };
    const auto turn = [&](const std::function<void(RingMod&)>& change) {
        RingMod ringMod = gentle;
        change(ringMod);
        return put(ringMod);
    };
    const auto inTurn = [](const Change& first, double seconds, const Change& second) -> Change {
        return [=](Tape& tape) {
            first(tape);
            tape.recordSeconds(seconds);
            second(tape);
        };
    };
    const Change off = turn([](RingMod& r) { r.isOn = false; });
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"amount to 0", edit([](Song& edited) { edited.tracks[0].sends[1] = Volume{0}; })},
        {"amount to 50", edit([](Song& edited) { edited.tracks[0].sends[1] = Volume{50}; })},
        {"frequency", turn([](RingMod& r) { r.frequency = RingModFrequency{440}; })},
        {"wave", turn([](RingMod& r) { r.wave = RingModWave{67}; })},
        {"direction up", turn([](RingMod& r) { r.direction = RingMod::Direction::up; })},
        {"direction down", turn([](RingMod& r) { r.direction = RingMod::Direction::down; })},
        {"wobble", turn([](RingMod& r) { r.wobble = RingModWobble{60}; })},
        {"sync", turn([](RingMod& r) { r.sync = true; })},
        {"follow notes", turn([](RingMod& r) { r.followNotes = true; })},
        {"mix 0", turn([](RingMod& r) { r.mix = RingModMix{0}; })},
        {"mix 100", turn([](RingMod& r) { r.mix = RingModMix{100}; })},
        {"taken out", put(NoEffect{})},
        {"off", off},
        {"off and on", inTurn(off, 0.002, put(gentle))},
        {"off and on again later", inTurn(off, 0.05, put(gentle))},
        {"a filter instead", put(TrackFilter{.cutoff = Cutoff{400}})},
        {"Play", [](Tape& tape) { tape.player.play(startOfSong(tape.song)); }},
        {"Stop", [](Tape& tape) { tape.player.stop(); }},
        {"another song without ring mod", [](Tape& tape) {
             Song other = songWithEchoes();
             other.identity = Identity();
             tape.change(other);
         }},
    };
    for (const int pitch : {48, 60}) {
        CAPTURE(pitch);
        for (const Named& each : all) {
            CAPTURE(each.name);
            CHECK(worstClick(song, each.change, pitch) < limit);
        }
        CHECK(worstClick(songWithEchoes(), put(gentle), pitch) < limit);
    }
}

TEST_CASE("sweeping distortion Magic across 0% at driven Gain does not click")
{
    for (const int gain : {60, 100}) {
        CAPTURE(gain);
        const Distortion off{.gain = DistortionGain{gain}, .magic = DistortionMagic{0}};
        const Distortion low{.gain = DistortionGain{gain}, .magic = DistortionMagic{10}};
        for (const bool isOnMaster : {false, true}) {
            CAPTURE(isOnMaster);
            Song song = songWithEchoes();
            const auto placeIn = [=](Song& edited) -> Effect& {
                return isOnMaster ? edited.masterEffects[1] : edited.effects[1];
            };
            placeIn(song) = off;
            song.tracks[0].sends[1] = Volume{100};
            const auto put = [&](const Effect& effect) {
                return edit([=](Song& edited) { placeIn(edited) = effect; });
            };
            for (const int pitch : {48, 60}) {
                CAPTURE(pitch);
                CHECK(clickAboveFuzz(song, put(low), pitch) < mostAboveFuzz);
                Song startingLow = song;
                placeIn(startingLow) = low;
                CHECK(clickAboveFuzz(startingLow, put(off), pitch) < mostAboveFuzz);
            }
        }
    }
}

TEST_CASE("nothing that happens to a gate clicks, and it does not click by itself")
{
    constexpr Gate quick{.threshold = GateThreshold{-12},
        .attack = GateAttack{GateAttack::lowest},
        .hold = GateHold{GateHold::lowest},
        .release = GateRelease{GateRelease::lowest}};
    Gate strict = quick; // The sine never opens it, and does not hold it open either.
    strict.threshold = GateThreshold{0};
    Song song = songWithEchoes();
    song.tracks[0].volume = Volume{60}; // The sine is at -7.5 dB then.
    song.tracks[0].sends[1] = Volume{100};
    const auto turn = [](const std::function<void(Gate&)>& change) {
        return edit([=](Song& edited) { change(std::get<Gate>(edited.effects[1])); });
    };
    const auto put = [](std::size_t place, const Effect& effect) {
        return edit([=](Song& edited) {
            edited.effects[place] = effect;
            edited.tracks[0].sends[place] = Volume{100};
        });
    };
    const auto turnFader = [](int percent) {
        return edit([=](Song& edited) { edited.tracks[0].volume = Volume{percent}; });
    };
    const auto inTurn = [](const Change& first, double seconds, const Change& second) -> Change {
        return [=](Tape& tape) {
            first(tape);
            tape.recordSeconds(seconds);
            second(tape);
        };
    };
    const Change takeOut = edit([](Song& edited) { edited.effects[1] = NoEffect{}; });
    const Change off = turn([](Gate& gate) { gate.isOn = false; });
    const Change on = turn([](Gate& gate) { gate.isOn = true; });
    const Change lowerThreshold = turn([](Gate& gate) { gate.threshold = GateThreshold{-12}; });
    const Change toAnotherSong = [](Tape& tape) {
        Song other = songWithEchoes();
        other.identity = Identity();
        other.masterVolume = Volume{20};
        tape.change(other);
    };

    // With a Release of 100 ms. It begins 25 to 28 ms after the fader goes down or Threshold goes up.
    constexpr double untilMiddleOfRelease = 0.075;
    const std::vector<Named> whileOpen{
        {"nothing", [](Tape&) {}},
        {"threshold up", turn([](Gate& gate) { gate.threshold = GateThreshold{0}; })},
        {"threshold up, and down in the middle of Release", inTurn(turn([](Gate& gate) {
             gate.threshold = GateThreshold{0};
             gate.release = GateRelease{100};
         }), untilMiddleOfRelease, lowerThreshold)},
        {"a shorter Hold while it waits", inTurn(turn([](Gate& gate) {
             gate.threshold = GateThreshold{0};
             gate.hold = GateHold{200};
         }), 0.06, turn([](Gate& gate) { gate.hold = GateHold{10}; }))},
        {"a shorter Release while it shuts", inTurn(turn([](Gate& gate) {
             gate.threshold = GateThreshold{0};
             gate.release = GateRelease{500};
         }), 0.1, turn([](Gate& gate) { gate.release = GateRelease{10}; }))},
        {"the sound gets quiet, so it shuts by itself", turnFader(5)},
        {"the sound gets loud again, so it opens by itself", inTurn(turnFader(5), 0.1, turnFader(60))},
        {"the sound gets loud again in the middle of Release", inTurn(edit([](Song& edited) {
             edited.tracks[0].volume = Volume{5};
             std::get<Gate>(edited.effects[1]).release = GateRelease{100};
         }), untilMiddleOfRelease, turnFader(60))},
        {"the note is let go", [](Tape& tape) { tape.player.letGo(0); }},
        {"another one put in", put(2, strict)},
        {"taken out", takeOut},
        {"off and on", inTurn(off, 0.002, on)},
        {"a filter instead", put(1, TrackFilter{.cutoff = Cutoff{400}})},
        {"instead of the delay", put(0, strict)},
        {"Play", [](Tape& tape) { tape.player.play(startOfSong(tape.song)); }},
        {"another song without a gate", toAnotherSong},
    };
    const std::vector<Named> whileShut{
        {"amount to 0", edit([](Song& edited) { edited.tracks[0].sends[1] = Volume{0}; })},
        {"a hand lowers Threshold", lowerThreshold},
        {"a shorter Attack while it opens", inTurn(turn([](Gate& gate) {
             gate.threshold = GateThreshold{-12};
             gate.attack = GateAttack{100};
         }), 0.05, turn([](Gate& gate) { gate.attack = GateAttack{1}; }))},
        {"taken out", takeOut},
        {"off and on", inTurn(off, 0.002, on)},
        {"off and on again later", inTurn(off, 0.05, on)},
        {"a delay instead", put(1, usual)},
        {"another song without a gate", toAnotherSong},
    };
    const auto check = [&](const Gate& gate, const std::vector<Named>& all) {
        song.effects[1] = gate;
        CAPTURE(gate.threshold.value());
        for (const Named& each : all)
            for (const int pitch : {60, 108}) {
                CAPTURE(each.name);
                CAPTURE(pitch);
                CHECK(worstClick(song, each.change, pitch) < limit);
            }
    };
    check(quick, whileOpen);
    check(strict, whileShut);
}

TEST_CASE("nothing that happens to a Maximizer of Master clicks")
{
    constexpr Maximizer strong{.loudness = MaximizerLoudness{40}, .release = MaximizerRelease{50}};
    Song song = songWithEchoes();
    song.masterEffects[1] = strong;
    const auto turn = [&](const std::function<void(Maximizer&)>& change) {
        return edit([=](Song& edited) {
            Maximizer maximizer = strong;
            change(maximizer);
            edited.masterEffects[1] = maximizer;
        });
    };
    const Change takeOut = edit([](Song& edited) { edited.masterEffects[1] = NoEffect{}; });
    const Change putIn = turn([](Maximizer&) {});
    const Change play = [](Tape& tape) { tape.player.play(startOfSong(tape.song)); };
    const auto goOver = [](const Song& next) {
        return [=](Tape& tape) {
            Song other = next;
            other.identity = Identity();
            tape.change(other);
        };
    };
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"loudness down", turn([](Maximizer& maximizer) { maximizer.loudness = MaximizerLoudness{0}; })},
        {"loudness up", turn([](Maximizer& maximizer) { maximizer.loudness = MaximizerLoudness{48}; })},
        {"ceiling", turn([](Maximizer& maximizer) { maximizer.ceiling = MaximizerCeiling{-24}; })},
        {"release", turn([](Maximizer& maximizer) { maximizer.release = MaximizerRelease{10}; })},
        {"off", turn([](Maximizer& maximizer) { maximizer.isOn = false; })},
        {"off and on", [&](Tape& tape) {
             turn([](Maximizer& maximizer) { maximizer.isOn = false; })(tape);
             tape.recordSeconds(0.002);
             putIn(tape);
         }},
        {"taken out", takeOut},
        {"taken out and back", [&](Tape& tape) {
             takeOut(tape);
             tape.recordSeconds(0.002);
             putIn(tape);
         }},
        {"another one put in", edit([&](Song& edited) { edited.masterEffects[3] = strong; })},
        {"a filter instead", edit([](Song& edited) {
             edited.masterEffects[1] = TrackFilter{.cutoff = Cutoff{400}};
         })},
        {"a delay behind it", edit([](Song& edited) { edited.masterEffects[2] = usual; })},
        {"Play", play},
        {"Stop", [](Tape& tape) { tape.player.stop(); }},
        {"another song with one", goOver(song)},
        {"another song without one", goOver(songWithEchoes())},
    };
    for (const int pitch : {60, 108}) {
        CAPTURE(pitch);
        for (const Named& each : all) {
            CAPTURE(each.name);
            CHECK(worstClick(song, each.change, pitch) < limit);
        }
        CHECK(worstClick(songWithEchoes(), putIn, pitch) < limit);
    }
}

/// Here the echoes go through it too, together with the notes.
TEST_CASE("nothing that happens to a tube drive of Master clicks")
{
    constexpr TubeDrive dirty{.drive = TubeDriveAmount{60}, .tone = TubeDriveTone{40}};
    Song song = songWithEchoes();
    song.masterEffects[1] = dirty;
    const auto turn = [&](const std::function<void(TubeDrive&)>& change) {
        return edit([=](Song& edited) {
            TubeDrive drive = dirty;
            change(drive);
            edited.masterEffects[1] = drive;
        });
    };
    const auto goOver = [](const Song& next) {
        return [=](Tape& tape) {
            Song other = next;
            other.identity = Identity();
            tape.change(other);
        };
    };
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"drive to 100", turn([](TubeDrive& drive) { drive.drive = TubeDriveAmount{100}; })},
        {"clean bass on", turn([](TubeDrive& drive) { drive.cleanBass = TubeDriveBass{150}; })},
        {"mode to tape", turn([](TubeDrive& drive) { drive.mode = TubeDrive::Mode::tape; })},
        {"mode to transistor", turn([](TubeDrive& drive) { drive.mode = TubeDrive::Mode::transistor; })},
        {"quiet", turn([](TubeDrive& drive) { drive.volume = TubeDriveVolume{TubeDriveVolume::lowest}; })},
        {"off", turn([](TubeDrive& drive) { drive.isOn = false; })},
        {"taken out", edit([](Song& edited) { edited.masterEffects[1] = NoEffect{}; })},
        {"another one put in", edit([&](Song& edited) { edited.masterEffects[3] = dirty; })},
        {"a delay instead", edit([](Song& edited) { edited.masterEffects[1] = usual; })},
        {"Play", [](Tape& tape) { tape.player.play(startOfSong(tape.song)); }},
        {"Stop", [](Tape& tape) { tape.player.stop(); }},
        {"another song with one", goOver(song)},
        {"another song without one", goOver(songWithEchoes())},
    };
    for (const int pitch : {36, 48}) {
        CAPTURE(pitch);
        for (const Named& each : all) {
            CAPTURE(each.name);
            CHECK(worstClick(song, each.change, pitch) < limit);
        }
        CHECK(worstClick(songWithEchoes(), turn([](TubeDrive&) {}), pitch) < limit);
    }
}

TEST_CASE("nothing that happens to an amp of Master clicks")
{
    constexpr Amp usualAmp{};
    Song song = songWithEchoes();
    song.masterEffects[1] = usualAmp;
    const auto turn = [&](const std::function<void(Amp&)>& change) {
        return edit([=](Song& edited) {
            Amp amp = usualAmp;
            change(amp);
            edited.masterEffects[1] = amp;
        });
    };
    const auto goOver = [](const Song& next) {
        return [=](Tape& tape) {
            Song other = next;
            other.identity = Identity();
            tape.change(other);
        };
    };
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"gain to 100", turn([](Amp& amp) { amp.gain = AmpGain{100}; })},
        {"box to wall", turn([](Amp& amp) { amp.box = Amp::Box::wall; })},
        {"box to direct", turn([](Amp& amp) { amp.box = Amp::Box::direct; })},
        {"mic to far rim", turn([](Amp& amp) { amp.mic = Amp::Mic::farRim; })},
        {"quiet", turn([](Amp& amp) { amp.volume = AmpVolume{AmpVolume::lowest}; })},
        {"off", turn([](Amp& amp) { amp.isOn = false; })},
        {"taken out", edit([](Song& edited) { edited.masterEffects[1] = NoEffect{}; })},
        {"a tube drive instead", edit([](Song& edited) { edited.masterEffects[1] = TubeDrive{}; })},
        {"Play", [](Tape& tape) { tape.player.play(startOfSong(tape.song)); }},
        {"Stop", [](Tape& tape) { tape.player.stop(); }},
        {"another song with one", goOver(song)},
        {"another song without one", goOver(songWithEchoes())},
    };
    for (const int pitch : {36, 48}) {
        CAPTURE(pitch);
        for (const Named& each : all) {
            CAPTURE(each.name);
            CHECK(worstClick(song, each.change, pitch) < limit);
        }
        CHECK(worstClick(songWithEchoes(), turn([](Amp&) {}), pitch) < limit);
    }
}

TEST_CASE("nothing that happens to a fuzz of Master clicks")
{
    Song song = songWithEchoes();
    song.masterEffects[1] = Fuzz{};
    const auto put = [](const Effect& effect) {
        return edit([=](Song& edited) { edited.masterEffects[1] = effect; });
    };
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"drive to 100", put(Fuzz{.drive = FuzzDrive{100}})},
        {"torn", put(Fuzz{.fuzz = FuzzAmount{100}})},
        {"octave on", put(Fuzz{.octave = FuzzOctave{80}})},
        {"octave to 100", put(Fuzz{.octave = FuzzOctave{100}})},
        {"starve on", put(Fuzz{.starve = FuzzStarve{75}})},
        {"starve to 100", put(Fuzz{.starve = FuzzStarve{100}})},
        {"quiet", put(Fuzz{.volume = FuzzVolume{FuzzVolume::lowest}})},
        {"off", put(Fuzz{.isOn = false})},
        {"taken out", put(NoEffect{})},
        {"a tube drive instead", put(TubeDrive{})},
        {"Play", [](Tape& tape) { tape.player.play(startOfSong(tape.song)); }},
        {"Stop", [](Tape& tape) { tape.player.stop(); }},
        {"another song without one", [](Tape& tape) {
             Song other = songWithEchoes();
             other.identity = Identity();
             tape.change(other);
         }},
    };
    for (const int pitch : {36, 48}) {
        CAPTURE(pitch);
        for (const Named& each : all) {
            CAPTURE(each.name);
            CHECK(clickAboveFuzz(song, each.change, pitch) < mostAboveFuzz);
        }
        CHECK(clickAboveFuzz(songWithEchoes(), put(Fuzz{}), pitch) < mostAboveFuzz);
    }
}

TEST_CASE("nothing that happens to a gate of Master clicks")
{
    constexpr Gate quick{.threshold = GateThreshold{-36},
        .attack = GateAttack{GateAttack::lowest},
        .hold = GateHold{GateHold::lowest},
        .release = GateRelease{GateRelease::lowest}};
    Gate strict = quick; // Nothing here opens it, and nothing holds it open either.
    strict.threshold = GateThreshold{0};
    Song song = songWithEchoes();
    song.tracks[0].volume = Volume{40};
    const auto put = [](const Effect& effect) {
        return edit([=](Song& edited) { edited.masterEffects[1] = effect; });
    };
    const auto goOver = [](Song next) -> Change {
        return [=](Tape& tape) {
            Song other = next;
            other.identity = Identity();
            tape.change(other);
        };
    };
    const auto isOff = [](Gate gate) {
        gate.isOn = false;
        return gate;
    };
    const auto check = [&](const Gate& gate, const std::vector<Named>& all) {
        song.masterEffects[1] = gate;
        CAPTURE(gate.threshold.value());
        for (const Named& each : all)
            for (const int pitch : {60, 108}) {
                CAPTURE(each.name);
                CAPTURE(pitch);
                CHECK(worstClick(song, each.change, pitch) < limit);
            }
    };
    song.masterEffects[1] = quick;
    check(quick,
        {
            {"nothing", [](Tape&) {}},
            {"threshold up", put(strict)},
            {"off", put(isOff(quick))},
            {"taken out", put(NoEffect{})},
            {"a delay instead", put(usual)},
            {"another one put in", edit([&](Song& edited) { edited.masterEffects[3] = strict; })},
            {"Play", [](Tape& tape) { tape.player.play(startOfSong(tape.song)); }},
            {"Stop", [](Tape& tape) { tape.player.stop(); }},
            {"another song with one", goOver(song)},
            {"another song without one", goOver(songWithEchoes())},
        });
    check(strict,
        {
            {"threshold down", put(quick)},
            {"off", put(isOff(strict))},
            {"taken out", put(NoEffect{})},
            {"another song without one", goOver(songWithEchoes())},
        });
}

TEST_CASE("nothing that happens to a filter clicks")
{
    constexpr TrackFilter dark{.cutoff = Cutoff{400}, .resonance = Resonance{50}};
    Song song = songWithEchoes();
    song.effects[1] = dark;
    song.tracks[0].sends[1] = Volume{100};
    const auto turn = [&](const std::function<void(TrackFilter&)>& change) {
        return edit([=](Song& edited) {
            TrackFilter filter = dark;
            change(filter);
            edited.effects[1] = filter;
        });
    };
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"amount to 0", edit([](Song& edited) { edited.tracks[0].sends[1] = Volume{0}; })},
        {"another one put in", edit([&](Song& edited) {
             edited.effects[2] = TrackFilter{.type = TrackFilter::Type::high};
             edited.tracks[0].sends[2] = Volume{100};
         })},
        {"high", turn([](TrackFilter& filter) { filter.type = TrackFilter::Type::high; })},
        {"band", turn([](TrackFilter& filter) { filter.type = TrackFilter::Type::band; })},
        {"cutoff up", turn([](TrackFilter& filter) { filter.cutoff = Cutoff{Cutoff::highest}; })},
        {"cutoff down", turn([](TrackFilter& filter) { filter.cutoff = Cutoff{Cutoff::lowest}; })},
        {"resonance", turn([](TrackFilter& filter) { filter.resonance = Resonance{100}; })},
        {"24 dB", turn([](TrackFilter& filter) { filter.slope = TrackFilter::Slope::of24; })},
        {"24 dB and back", [&](Tape& tape) {
             turn([](TrackFilter& filter) { filter.slope = TrackFilter::Slope::of24; })(tape);
             tape.recordSeconds(stepSeconds);
             turn([](TrackFilter&) {})(tape);
         }},
        {"taken out", edit([](Song& edited) { edited.effects[1] = NoEffect{}; })},
        {"off and on", [&](Tape& tape) {
             turn([](TrackFilter& filter) { filter.isOn = false; })(tape);
             tape.recordSeconds(0.002);
             turn([](TrackFilter&) {})(tape);
         }},
        {"a delay instead", edit([](Song& edited) { edited.effects[1] = usual; })},
        {"instead of the delay", edit([&](Song& edited) { edited.effects[0] = dark; })},
        {"Play", [](Tape& tape) { tape.player.play(startOfSong(tape.song)); }},
        {"another song without a filter", [](Tape& tape) {
             Song other = songWithEchoes();
             other.identity = Identity();
             other.masterVolume = Volume{20};
             tape.change(other);
         }},
        {"another song after a quiet one", [](Tape& tape) {
             edit([](Song& edited) { edited.masterVolume = Volume{20}; })(tape);
             tape.recordSeconds(stepSeconds);
             Song other = songWithEchoes();
             other.identity = Identity();
             tape.change(other);
         }},
    };
    for (const Named& each : all)
        for (const int pitch : {60, 108}) {
            CAPTURE(each.name);
            CAPTURE(pitch);
            CHECK(worstClick(song, each.change, pitch) < limit);
        }
}

TEST_CASE("nothing that happens to a filter with Follow clicks, and it does not click by itself")
{
    constexpr TrackFilter wah{.cutoff = Cutoff{400}, .resonance = Resonance{50}, .follow = Follow{100}};
    Song song = songWithEchoes();
    song.effects[1] = wah;
    song.tracks[0].sends[1] = Volume{100};
    const auto turn = [&](const std::function<void(TrackFilter&)>& change) {
        return edit([=](Song& edited) {
            TrackFilter filter = wah;
            change(filter);
            edited.effects[1] = filter;
        });
    };
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"it closes instead", turn([](TrackFilter& filter) { filter.follow = Follow{-100}; })},
        {"no Follow", turn([](TrackFilter& filter) { filter.follow = Follow{0}; })},
        {"a silent Sidechain", turn([](TrackFilter& filter) { filter.sidechain = Sidechain{9}; })},
        {"Wobble", turn([](TrackFilter& filter) { filter.wobble = Wobble{100}; })},
        {"24 dB", turn([](TrackFilter& filter) { filter.slope = TrackFilter::Slope::of24; })},
        {"off", turn([](TrackFilter& filter) { filter.isOn = false; })},
        {"Play again", [](Tape& tape) { tape.player.play(startOfSong(tape.song)); }},
        {"Stop", [](Tape& tape) { tape.player.stop(); }},
    };
    for (const int pitch : {60, 108}) {
        CAPTURE(pitch);
        for (const Named& each : all) {
            CAPTURE(each.name);
            CHECK(worstClick(song, each.change, pitch, true) < limit);
            CHECK(worstClick(song, each.change, pitch) < limit); // While the song stands still.
        }
    }
}

TEST_CASE("nothing that happens to a filter with Wobble clicks, and it does not click by itself")
{
    using Shape = TrackFilter::Shape;
    constexpr TrackFilter strong{.wobble = Wobble{100}, .shape = Shape::square, .steps = WobbleSteps{1}};
    Song song = songWithEchoes();
    song.effects[1] = strong;
    song.tracks[0].sends[1] = Volume{100};
    const auto turn = [&](const std::function<void(TrackFilter&)>& change) {
        return edit([=](Song& edited) {
            TrackFilter filter = strong;
            change(filter);
            edited.effects[1] = filter;
        });
    };
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"ramp", turn([](TrackFilter& filter) { filter.shape = Shape::ramp; })},
        {"random", turn([](TrackFilter& filter) { filter.shape = Shape::random; })},
        {"upside down", turn([](TrackFilter& filter) { filter.wobble = Wobble{-100}; })},
        {"no Wobble", turn([](TrackFilter& filter) { filter.wobble = Wobble{0}; })},
        {"a third of a step", turn([](TrackFilter& filter) { filter.steps = WobbleSteps{1, 3}; })},
        {"without Sync", turn([](TrackFilter& filter) { filter.sync = false; })},
        {"24 dB", turn([](TrackFilter& filter) { filter.slope = TrackFilter::Slope::of24; })},
        {"cutoff up", turn([](TrackFilter& filter) { filter.cutoff = Cutoff{Cutoff::highest}; })},
        {"tempo", edit([](Song& edited) { edited.tempo = Tempo{93}; })},
        {"a jump in a long sweep, and the start of the song", [&](Tape& tape) {
             turn([](TrackFilter& filter) {
                 filter.shape = Shape::ramp;
                 filter.steps = WobbleSteps{64};
             })(tape);
             tape.recordSeconds(stepSeconds);
             tape.player.jumpTo({0, stepCount - 2});
         }},
        {"Play again", [](Tape& tape) { tape.player.play(startOfSong(tape.song)); }},
        {"Stop", [](Tape& tape) { tape.player.stop(); }},
    };
    for (const int pitch : {60, 108}) {
        CAPTURE(pitch);
        for (const Named& each : all) {
            CAPTURE(each.name);
            CHECK(worstClick(song, each.change, pitch, true) < limit);
            CHECK(worstClick(song, each.change, pitch) < limit); // While the song stands still.
        }
    }
}

TEST_CASE("nothing that happens to four tracks together clicks, whatever they go through")
{
    Eq ringing;
    ringing.bands[1] = {.frequency = EqFrequency{260}, .gain = EqGain{EqGain::highest}, .q = EqQ{EqQ::highest}};
    const std::vector<std::pair<std::string, Effect>> passages{{"nothing", NoEffect{}},
        {"a filter", TrackFilter{.cutoff = Cutoff{400}, .resonance = Resonance{80}}}, {"an EQ", ringing},
        {"a compressor", Compressor{.threshold = CompressorThreshold{-30}, .attack = CompressorAttack{1}}}};
    const auto opened = [](Tape& tape) {
        Song other = songWithEchoes();
        other.identity = Identity();
        tape.change(other);
    };
    const std::vector<Named> all{
        {"volume to 0", edit([](Song& edited) { edited.trackGroups[0].volume = Volume{0}; })},
        {"volume to 0 and back", [](Tape& tape) {
             edit([](Song& edited) { edited.trackGroups[0].volume = Volume{0}; })(tape);
             tape.recordSeconds(0.011);
             edit([](Song& edited) { edited.trackGroups[0].volume = Volume{100}; })(tape);
         }},
        {"MUTE", edit([](Song& edited) { edited.trackGroups[0].mute = true; })},
        {"SOLO of others", edit([](Song& edited) { edited.trackGroups[1].solo = true; })},
        {"another song while they are quiet", [&](Tape& tape) {
             edit([](Song& edited) { edited.trackGroups[0].volume = Volume{20}; })(tape);
             tape.recordSeconds(stepSeconds);
             opened(tape);
         }},
        {"another song on their way down", [&](Tape& tape) {
             edit([](Song& edited) { edited.trackGroups[0].volume = Volume{0}; })(tape);
             tape.recordSeconds(0.011);
             opened(tape);
         }},
    };
    for (const auto& [passage, effect] : passages)
        for (const Named& each : all)
            for (const int pitch : {60, 108}) {
                CAPTURE(passage);
                CAPTURE(each.name);
                CAPTURE(pitch);
                Song song = songWithEchoes();
                song.effects[1] = effect;
                song.tracks[0].sends[1] = Volume{100};
                CHECK(worstClick(song, each.change, pitch) < limit);
            }
}

TEST_CASE("nothing that happens to the effects of four tracks together clicks")
{
    constexpr Maximizer strong{.loudness = MaximizerLoudness{40}, .release = MaximizerRelease{50}};
    const auto put = [](std::size_t group, const Effect& effect) {
        return edit([=](Song& edited) { edited.trackGroups[group].effects[1] = effect; });
    };
    const auto goOver = [](const Song& next) -> Change {
        return [=](Tape& tape) {
            Song other = next;
            other.identity = Identity();
            tape.change(other);
        };
    };
    const std::vector<std::pair<std::string, Effect>> kinds{{"a delay", usual},
        {"a filter", TrackFilter{.cutoff = Cutoff{400}, .resonance = Resonance{80}}},
        {"a compressor", Compressor{.threshold = CompressorThreshold{-30}, .attack = CompressorAttack{10}}},
        {"a maximizer", strong}};
    for (const auto& [kind, effect] : kinds) {
        CAPTURE(kind);
        Song song = songWithEchoes();
        song.trackGroups[0].effects[1] = effect;
        const std::vector<Named> all{
            {"nothing", [](Tape&) {}},
            {"taken out", put(0, NoEffect{})},
            {"taken out and back", [&](Tape& tape) {
                 put(0, NoEffect{})(tape);
                 tape.recordSeconds(0.002);
                 put(0, effect)(tape);
             }},
            {"a maximizer instead", put(0, strong)},
            {"a maximizer for four others", put(2, strong)},
            {"volume to 0", edit([](Song& edited) { edited.trackGroups[0].volume = Volume{0}; })},
            {"Play", [](Tape& tape) { tape.player.play(startOfSong(tape.song)); }},
            {"Stop", [](Tape& tape) { tape.player.stop(); }},
            {"another song with one", goOver(song)},
            {"another song without one", goOver(songWithEchoes())},
        };
        for (const int pitch : {60, 108}) {
            CAPTURE(pitch);
            for (const Named& each : all) {
                CAPTURE(each.name);
                CHECK(worstClick(song, each.change, pitch) < limit);
            }
            CHECK(worstClick(songWithEchoes(), put(0, effect), pitch) < limit);
        }
    }
}

TEST_CASE("an effect that moves to another place, or changes places with another one, does not click")
{
    constexpr int onMaster = firstPlaceOf(Rack::master), onFourTracks = firstPlaceOf(Rack::group1);
    Song song = songWithEchoes();
    song.effects[1] = TrackFilter{.cutoff = Cutoff{400}, .resonance = Resonance{80}};
    song.tracks[0].sends[1] = Volume{100};
    effectAt(song, onMaster + 1) = Compressor{.threshold = CompressorThreshold{-30}, .attack = CompressorAttack{10}};
    const auto move = [](int from, int to) {
        return edit([=](Song& edited) { REQUIRE(moveEffect(from, to).change(edited).ok()); });
    };
    const std::vector<Named> all{
        {"a delay among FX 1 to 8", move(0, 4)},
        {"a filter among FX 1 to 8", move(1, 4)},
        {"a swap among FX 1 to 8", move(0, 1)},
        {"a delay to Master", move(0, onMaster + 2)},
        {"a filter to Master", move(1, onMaster + 2)},
        {"a filter to four tracks", move(1, onFourTracks)},
        {"a compressor from Master", move(onMaster + 1, 4)},
        {"a compressor from Master to four tracks", move(onMaster + 1, onFourTracks)},
        {"a swap with one of Master", move(1, onMaster + 1)},
        {"there and back", [&](Tape& tape) {
             move(0, 4)(tape);
             tape.recordSeconds(0.002);
             move(4, 0)(tape);
         }},
    };
    for (const Named& each : all)
        for (const int pitch : {60, 108}) {
            CAPTURE(each.name);
            CAPTURE(pitch);
            CHECK(worstClick(song, each.change, pitch, true) < limit);
        }
}

TEST_CASE("nothing that happens to a chorus clicks, across FX Insert, FX Send, group strip, and Master")
{
    constexpr Chorus base{.speed = ChorusSpeed{80},
        .depth = ChorusDepth{60},
        .voices = ChorusVoices{3},
        .stereo = ChorusStereo{75},
        .mix = ChorusMix{50}};
    Song song = songWithEchoes();
    song.effects[0] = base;
    const auto turn = [&](const std::function<void(Chorus&)>& change) {
        return edit([=](Song& edited) {
            Chorus chorus = base;
            change(chorus);
            edited.effects[0] = chorus;
        });
    };
    const std::vector<Named> all{
        {"nothing", [](Tape&) {}},
        {"send to 0", edit([](Song& edited) { edited.tracks[0].sends[0] = Volume{0}; })},
        {"voices 3 to 8", turn([](Chorus& chorus) { chorus.voices = ChorusVoices{8}; })},
        {"voices 3 to 1", turn([](Chorus& chorus) { chorus.voices = ChorusVoices{1}; })},
        {"depth to 100", turn([](Chorus& chorus) { chorus.depth = ChorusDepth{100}; })},
        {"stereo to 0", turn([](Chorus& chorus) { chorus.stereo = ChorusStereo{0}; })},
        {"mix to 100 vibrato", turn([](Chorus& chorus) { chorus.mix = ChorusMix{100}; })},
        {"mix to 0 dry", turn([](Chorus& chorus) { chorus.mix = ChorusMix{0}; })},
        {"clean bass on", turn([](Chorus& chorus) { chorus.cleanBass = ChorusBass{150}; })},
        {"warm on", turn([](Chorus& chorus) { chorus.warm = true; })},
        {"sync on", turn([](Chorus& chorus) { chorus.sync = true; })},
        {"off", turn([](Chorus& chorus) { chorus.isOn = false; })},
        {"off and on", [&](Tape& tape) {
             turn([](Chorus& chorus) { chorus.isOn = false; })(tape);
             tape.recordSeconds(stepSeconds);
             turn([](Chorus&) {})(tape);
         }},
        {"taken out", edit([](Song& edited) { edited.effects[0] = NoEffect{}; })},
        {"another song", [base](Tape& tape) {
             Song other = songWithEchoes();
             other.effects[0] = base;
             other.masterVolume = Volume{20};
             tape.change(other);
         }},
    };
    for (const Named& each : all) {
        CAPTURE(each.name);
        CHECK(worstClick(song, each.change, 60) < limit);
    }
    const Change sync = turn([](Chorus& chorus) { chorus.sync = true; });
    CHECK(worstClick(song, sync, 60, true) < limit);
    song.effectsTurnedAround[0] = true;
    CHECK(worstClick(song, sync, 60, true) < limit);
    Song strip = songWithEchoes();
    strip.effects[0] = NoEffect{};
    strip.trackGroups[0].effects[0] = base;
    CHECK(worstClick(strip, edit([](Song& edited) { edited.trackGroups[0].effects[0] = NoEffect{}; }), 60) < limit);
    Song onMaster = songWithEchoes();
    onMaster.effects[0] = NoEffect{};
    onMaster.masterEffects[0] = base;
    CHECK(worstClick(onMaster, edit([](Song& edited) { edited.masterEffects[0] = NoEffect{}; }), 60) < limit);
    CHECK(worstClick(onMaster, edit([](Song& edited) {
        std::get<Chorus>(edited.masterEffects[0]).mix = ChorusMix{100};
    }), 60) < limit);
}

TEST_CASE("nothing that happens to a flanger clicks, including toggling Through zero and Sync")
{
    constexpr Flanger starting{.sync = false,
        .steps = FlangerSteps{8},
        .speed = FlangerSpeed{120},
        .depth = FlangerDepth{70},
        .delay = FlangerDelay{15},
        .feedback = FlangerFeedback{65},
        .stereo = FlangerStereo{60},
        .mix = FlangerMix{50},
        .throughZero = false};
    const auto turnFlanger = [=](const std::function<void(Flanger&)>& change) {
        return edit([=](Song& song) {
            Flanger flanger = starting;
            change(flanger);
            song.effects[1] = flanger;
        });
    };
    Song song = songWithEchoes();
    song.effects[1] = starting;
    song.tracks[0].sends[1] = Volume{100};

    const std::vector<Named> all{
        {"switched off", turnFlanger([](Flanger& f) { f.isOn = false; })},
        {"taken out", edit([](Song& s) { s.effects[1] = NoEffect{}; })},
        {"Through zero on", turnFlanger([](Flanger& f) { f.throughZero = true; })},
        {"Sync on", turnFlanger([](Flanger& f) { f.sync = true; })},
        {"Feedback inverted", turnFlanger([](Flanger& f) { f.feedback = FlangerFeedback{-85}; })},
        {"Delay moved", turnFlanger([](Flanger& f) { f.delay = FlangerDelay{85}; })},
        {"Depth maxed", turnFlanger([](Flanger& f) { f.depth = FlangerDepth{100}; })},
        {"Stereo spread", turnFlanger([](Flanger& f) { f.stereo = FlangerStereo{100}; })},
        {"Mix changed", turnFlanger([](Flanger& f) { f.mix = FlangerMix{100}; })},
    };
    for (const Named& each : all)
        for (const int pitch : {60, 84}) {
            CAPTURE(each.name);
            CAPTURE(pitch);
            CHECK(worstClick(song, each.change, pitch, true) < limit);
        }

    // Toggling Through zero back Off while ringing must also be click-free.
    Song tzSong = song;
    std::get<Flanger>(tzSong.effects[1]).throughZero = true;
    const Change tzOff = edit([](Song& s) { std::get<Flanger>(s.effects[1]).throughZero = false; });
    for (const int pitch : {60, 84}) {
        CAPTURE(pitch);
        CHECK(worstClick(tzSong, tzOff, pitch, true) < limit);
    }
}
