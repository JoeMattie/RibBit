// How long a note rings in the grid and on the chips. The screen has to show what is heard, so the real voice, the
// real sequencer and the real sound are held against it.

#include "core/playback/Sequencer.h"
#include "core/playback/Timing.h"
#include "synth/instruments/Presets.h"
#include "synth/voices/Envelope.h"
#include "synth/voices/HeldTime.h"
#include "synth/voices/NoteLoudness.h"
#include "synth/voices/Tails.h"
#include "synth/voices/Voice.h"
#include "synth/voices/tests/Measure.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::measure;

namespace {

InstrumentSound soundWith(const Settings& settings)
{
    Instrument instrument;
    for (const auto& [id, setting] : settings)
        instrument.controls[id] = setting.value;
    return InstrumentSound(instrument);
}

InstrumentSound preset(std::string_view name)
{
    const auto& presets = builtInPresets();
    const auto found = std::ranges::find(presets, name, [](const Preset& each) { return each.sound.name; });
    REQUIRE(found != presets.end());
    return InstrumentSound(found->sound);
}

/// Any setting of the controls that move a tail. A third of these sounds end by themselves, as drums do.
Settings anySettings(std::mt19937& random)
{
    Settings settings;
    for (const Control control : {Control::attack, Control::decay, Control::sustain, Control::release,
             Control::lengthSync, Control::lengthMs, Control::lengthSteps}) {
        const ControlInfo& info = controlInfo(control);
        const double turned = static_cast<double>(random() % 1001) / 1000;
        settings[std::string(info.id)].value = toStore(info, valueAt(info, turned));
    }
    if (random() % 3 == 0)
        settings["sustain"] = 0.0;
    return settings;
}

// At this sample rate and these tempos, a tick is a whole number of samples, and 15 ms are a whole number of ticks. So
// neither the voice nor the tail has anything to round, and they have to agree on every tick.
constexpr double wholeRate = 56000;
constexpr std::array tempos{40, 60, 100, 120, 150, 200, 280};

/// Whether the small steps of an Envelope add up to a whole Attack of this many samples. Where they stay a hair below,
/// its Decay begins a sample late.
bool isReachedInTime(double attackFrames)
{
    double rise = 0;
    for (int frame = 0; frame < static_cast<int>(attackFrames); ++frame)
        rise += 1 / attackFrames;
    return rise >= 1;
}

Settings anySettingsInWholeTicks(std::mt19937& random)
{
    const auto anyTime = [&](unsigned most) { return 15.0 * static_cast<double>(1 + random() % most); };
    Settings settings = anySettings(random);
    double attack = anyTime(40);
    while (!isReachedInTime(attack * wholeRate / 1000))
        attack = anyTime(40);
    settings["attack"] = attack;
    settings["length_ms"] = "off";
    if (random() % 3 != 0)
        settings["length_ms"] = anyTime(200);
    return settings;
}

/// A real voice that is read after each sample.
class RealVoice {
public:
    RealVoice(double rate, double newFramesPerStep) : framesPerStep(newFramesPerStep) { voice.prepare(rate); }

    void start(const InstrumentSound& newSound, double stepsLate = 0)
    {
        sound = &newSound;
        voice.start(Note{}, newSound, 1, stepsLate);
    }
    void glide(double stepsLate) { voice.glideTo(Note{}, stepsLate); }
    void release() { voice.release(); }
    bool isHeld() const { return voice.isHeld(); }
    double loudness() const { return voice.loudness(); }

    double next()
    {
        float left = 0, right = 0;
        voice.follow(sound, framesPerStep);
        voice.addTo({{&left, 1}, {&right, 1}});
        return voice.loudness();
    }

private:
    Voice voice;
    const InstrumentSound* sound = nullptr;
    double framesPerStep;
};

/// The envelope and the Length of a voice without its sound, which makes it quick enough for long searches. The first
/// test here holds it against the real voice.
class PlayedLoudness {
public:
    PlayedLoudness(const InstrumentSound& sound, double rate, double framesPerStep)
    {
        HeldTime held;
        held.prepare(rate);
        held.start(0);
        held.setStepLength(framesPerStep);
        held.setLength(sound);
        framesLeft = held.framesLeft();

        PlayedControls controls;
        controls.jumpTo(sound);
        envelope.prepare(rate);
        envelope.start(controls);
        envelope.beginTick(controls, 1);
    }

    void release() { envelope.release(); }
    bool isReleased() const { return envelope.isReleased(); }

    float next()
    {
        if (framesLeft-- == 0)
            release();
        return envelope.next();
    }

private:
    Envelope envelope;
    std::int64_t framesLeft;
};

using Slots = std::map<int, Slot>;

TrackSlots trackWith(const Slots& slots)
{
    TrackSlots track;
    for (const auto& [step, slot] : slots)
        track.at(static_cast<std::size_t>(step)) = slot;
    return track;
}

Slot note(int instrument = 1)
{
    return Note{.instrument = InstrumentNumber{instrument}};
}

Slot glideNote(int instrument = 1)
{
    return Note{.instrument = InstrumentNumber{instrument}, .glide = true};
}

struct Speed {
    int tempo;
    int shuffle;
};
constexpr std::array<Speed, 6> speeds{{{40, 0}, {120, 0}, {280, 0}, {40, 60}, {120, 60}, {280, 60}}};

std::vector<Tail> tailsAt(const Speed& speed, const Slots& slots, const std::vector<InstrumentSound>& sounds)
{
    const TrackSlots track = trackWith(slots);
    return tailsOf(track, endSteps(std::span<const TrackSlots>(&track, 1)), sounds, Tempo{speed.tempo},
        Shuffle{speed.shuffle});
}

/// The corners of the controls that move a slot's count: Length, Attack, Decay and Sustain, with Release 10 s.
/// Length is 10 ms, a little more than 6, 7 and 10 ticks, or 2 steps at this tempo.
std::vector<Settings> cornerSounds(int tempo)
{
    const double tickMs = 75.0 / tempo;
    struct LengthCorner {
        bool steps;
        double value;
    };
    const std::array lengths{LengthCorner{false, 10.0}, LengthCorner{false, (6.0 + 0.1) * tickMs},
        LengthCorner{false, (7.0 + 0.1) * tickMs}, LengthCorner{false, (10.0 + 0.1) * tickMs},
        LengthCorner{true, 2.0}};
    const std::array attacks{10.0, 5000.0};
    const std::array decays{10.0, 10000.0};
    const std::array sustains{0.0, 40.0, 100.0};
    std::vector<Settings> all;
    for (const LengthCorner& length : lengths)
        for (const double attack : attacks)
            for (const double decay : decays)
                for (const double sustain : sustains) {
                    Settings settings{
                        {"attack", attack}, {"decay", decay}, {"sustain", sustain}, {"release", 10000.0}};
                    if (length.steps) {
                        settings["length_sync"] = "on";
                        settings["length_steps"] = "2_steps";
                    } else {
                        settings["length_sync"] = "off";
                        settings["length_ms"] = length.value;
                    }
                    all.push_back(std::move(settings));
                }
    return all;
}

/// Bit n is set when slot n counts.
std::uint32_t filledSlots(const Tail& tail)
{
    std::uint32_t slots = 0;
    for (int slot = 0; slot < stepCount; ++slot)
        if (tail.fills(slot))
            slots |= std::uint32_t{1} << slot;
    return slots;
}

std::uint32_t modelFilledSlots(const InstrumentSound& sound, int tempo, int shuffle)
{
    TrackSlots track;
    track[0] = note();
    const std::vector sounds{sound};
    const std::vector<Tail> tails = tailsOf(track, endSteps(std::span<const TrackSlots>(&track, 1)), sounds,
        Tempo{tempo}, Shuffle{shuffle});
    return filledSlots(tails.at(0));
}

/// The first and the last sample of a note on step 1 that is at least a tenth of full loudness, counted from 1. Both
/// are 0 when there is none.
struct LoudFrames {
    int first = 0;
    int last = 0;
};
LoudFrames playedLoudFrames(const InstrumentSound& sound, int tempo, double rate)
{
    const double oneStep = framesPerStep(Tempo{tempo}, rate);
    PlayedLoudness played(sound, rate, oneStep);
    LoudFrames loud;
    for (int frame = 1; frame <= static_cast<int>(stepCount * oneStep); ++frame) {
        if (static_cast<double>(played.next()) >= 0.1) {
            loud.first = loud.first == 0 ? frame : loud.first;
            loud.last = frame;
        } else if (loud.last > 0 || played.isReleased()) { // It only falls from here on.
            break;
        }
    }
    return loud;
}

/// What a chip would show if it listened to the voice at the sample nearest to the middle of each slot.
std::uint32_t playedSlots(const LoudFrames& loud, int tempo, int shuffle, double rate)
{
    std::uint32_t slots = 1; // That of the note itself always counts.
    for (int slot = 1; slot < stepCount; ++slot) {
        const auto twiceTheMiddle = stepStartTick(slot, Shuffle{shuffle}) + stepStartTick(slot + 1, Shuffle{shuffle});
        const auto frame = std::lround(exactFrame(static_cast<double>(twiceTheMiddle) / 2, Tempo{tempo}, rate));
        if (frame >= loud.first && frame <= loud.last)
            slots |= std::uint32_t{1} << slot;
    }
    return slots;
}

/// Short notes that fade slowly, so that a small mistake at the start moves the end a long way. Their Attack is not a
/// whole number of ticks, and their Length ends in the Attack, right after it or in the Decay.
std::vector<Settings> shortNotes()
{
    std::vector<Settings> all;
    for (const double attack : {3.0, 8.0, 10.0, 11.0, 25.3})
        for (const double afterAttack : {-0.5, 0.0, 0.2, 1.0, 3.0, 7.0})
            for (const double decay : {10.0, 17.0})
                for (const double sustain : {0.0, 5.0})
                    all.push_back({{"attack", attack}, {"length_ms", std::max(10.0, attack + afterAttack)},
                        {"decay", decay}, {"sustain", sustain}, {"release", 10000.0}});
    return all;
}

struct AnyNote {
    Settings settings;
    int tempo;
    int shuffle;
    double rate;
};

/// Anything that the knobs allow, but mostly short times and a long Release.
AnyNote anyNote(std::mt19937& random)
{
    const auto below = [&](unsigned count) { return static_cast<int>(random() % count); };
    const auto between = [&](double lowest, double highest) {
        const double value = lowest * std::pow(highest / lowest, below(1000001) / 1e6);
        return below(2) == 0 ? value : std::round(value); // People type whole numbers.
    };
    const double attack = below(4) == 0 ? between(1, 5000) : between(1, 40);
    const double decay = below(3) == 0 ? between(10, 10000) : between(10, 40);
    const std::array sustains{0.0, static_cast<double>(below(20)), below(1001) / 10.0};
    Settings settings{{"attack", attack}, {"decay", decay}, {"sustain", sustains[random() % 3]},
        {"release", below(3) == 0 ? between(10, 10000) : between(5000, 10000)}};
    if (below(4) == 0) {
        const ControlInfo& steps = controlInfo(Control::lengthSteps);
        settings["length_sync"] = "on";
        settings["length_steps"].value = toStore(steps, below(static_cast<unsigned>(steps.highest) + 1));
    } else if (below(3) == 0) {
        settings["length_ms"] = between(10, 10000);
    } else {
        settings["length_ms"] = std::clamp(attack + between(0.1, 2 * decay) - 1, 10.0, 10000.0);
    }
    return {std::move(settings), 40 + below(241), below(101), below(2) == 0 ? 44100.0 : 48000.0};
}

/// Where the playhead is this many milliseconds after the start of a step.
double placeAfter(int step, double ms, const Speed& speed)
{
    const auto lengthOf = [&](int each) {
        return 15000.0 / speed.tempo * (1 + (each % 2 == 0 ? speed.shuffle : -speed.shuffle) / 200.0);
    };
    for (; ms >= lengthOf(step); ++step)
        ms -= lengthOf(step);
    return step + ms / lengthOf(step);
}

/// One tick in the shortest step of these speeds.
bool isNear(double place, double wanted)
{
    return std::abs(place - wanted) <= 0.0075;
}

/// The loudness of the first track at the start of each tick, as the sequencer and a voice play it.
std::vector<double> play(const Song& song, const std::vector<InstrumentSound>& sounds)
{
    const double oneStep = framesPerStep(song.tempo, wholeRate);
    const auto framesPerTick = static_cast<std::size_t>(std::lround(oneStep / ticksPerStep));
    std::vector<double> heard(
        static_cast<std::size_t>(stepStartTick(playedStepCount(song.patterns[0]), song.shuffle)));
    std::vector<NoteEvent> events;
    Sequencer sequencer(wholeRate);
    sequencer.play(startOfSong(song));
    sequencer.render(song, static_cast<int>(heard.size() * framesPerTick), events);

    std::optional<RealVoice> voice;
    const auto take = [&](const NoteEvent& event) { // As TrackVoices does. The last test here listens to the real ones.
        const auto* start = std::get_if<NoteStart>(&event.action);
        if (!start) {
            if (voice)
                voice->release();
            return;
        }
        if (start->note.glide && voice && voice->isHeld())
            return voice->glide(start->stepsLate);
        voice.reset();
        const auto index = static_cast<std::size_t>(start->note.instrument.value() - 1);
        if (index < sounds.size())
            voice.emplace(wholeRate, oneStep).start(sounds[index], start->stepsLate);
    };

    int frame = 0;
    auto event = events.begin();
    for (double& loudness : heard) {
        for (; event != events.end() && event->frame == frame; ++event)
            if (event->track == 0)
                take(*event);
        loudness = voice ? voice->loudness() : 0;
        for (std::size_t each = 0; voice && each < framesPerTick; ++each)
            voice->next();
        frame += static_cast<int>(framesPerTick);
    }
    return heard;
}

/// What a tail should say about a note that is heard like this, in ticks from its start.
struct Times {
    std::size_t loudFrom = 0;
    std::size_t loudTo = 0;
    std::size_t end = 0;
};
Times timesOf(std::span<const double> heard)
{
    Times times{.end = heard.size()};
    while (times.end > 0 && heard[times.end - 1] < 0.001)
        --times.end;
    times.loudTo = times.end;
    while (times.loudTo > 0 && heard[times.loudTo - 1] < 0.1)
        --times.loudTo;
    while (times.loudFrom < times.loudTo && heard[times.loudFrom] < 0.1)
        ++times.loudFrom;
    return times;
}

/// Notes, glides and stops anywhere, often with a break, and some notes for an instrument that is not there.
TrackSlots anyTrack(std::mt19937& random, int instruments)
{
    TrackSlots track;
    for (Slot& slot : track)
        if (const auto dice = random() % 20; dice < 5)
            slot = note(1 + static_cast<int>(random() % static_cast<unsigned>(instruments + 1)));
        else if (dice < 8)
            slot = glideNote(1 + static_cast<int>(random() % static_cast<unsigned>(instruments + 1)));
        else if (dice < 9)
            slot = Stop{};
    if (random() % 2 == 0)
        track[8 + random() % 24] = PatternBreak{};
    return track;
}

} // namespace

TEST_CASE("what these tests take for the voice is as loud as the real one on every sample")
{
    std::mt19937 random(1);
    std::vector<InstrumentSound> sounds;
    for (const Preset& each : builtInPresets())
        sounds.emplace_back(each.sound);
    for (int count = 0; count < 40; ++count)
        sounds.push_back(soundWith(anySettings(random)));
    for (const InstrumentSound& sound : sounds) {
        const double rate = random() % 2 == 0 ? 44100 : 48000;
        const double oneStep = framesPerStep(Tempo{40 + static_cast<int>(random() % 241)}, rate);
        RealVoice voice(rate, oneStep);
        voice.start(sound);
        PlayedLoudness played(sound, rate, oneStep);
        int different = 0;
        for (int frame = 0; frame < static_cast<int>(rate); ++frame)
            different += static_cast<double>(played.next()) != voice.next();
        CHECK(different == 0);
    }
}

TEST_CASE("a note is as loud at any moment as the voice is, also when it is let go early")
{
    std::mt19937 random(4);
    for (int count = 0; count < 40; ++count) {
        CAPTURE(count);
        const InstrumentSound sound = soundWith(anySettingsInWholeTicks(random));
        const Tempo tempo{tempos[random() % tempos.size()]};
        PlayedLoudness played(sound, wholeRate, framesPerStep(tempo, wholeRate));
        NoteLoudness shown(sound, framesPerStep(tempo, 1000));
        const int frames = static_cast<int>(wholeRate);
        const int letGoAt = static_cast<int>(random() % static_cast<unsigned>(2 * frames)); // Half of them never.
        int different = 0;
        for (int frame = 0; frame < frames; ++frame) {
            const auto msAfter = [](int samples) { return 1000 * samples / wholeRate; };
            if (frame == letGoAt && !played.isReleased()) {
                played.release();
                shown.letGoAt(msAfter(frame));
            }
            different += std::abs(played.next() - shown.at(msAfter(frame + 1))) > 0.00001f;
        }
        CHECK(different == 0);
    }
}

TEST_CASE("the tail of every built-in sound ends on the tick where the real voice has faded")
{
    for (const Preset& each : builtInPresets())
        for (const int tempo : {40, 120, 280}) {
            CAPTURE(each.sound.name);
            CAPTURE(tempo);
            Pattern pattern{.id = lowestPatternId};
            pattern.slots[0] = trackWith({{0, note()}, {8, PatternBreak{}}});
            Song song = songOf(pattern);
            song.tempo = Tempo{tempo};
            const std::vector sounds{InstrumentSound(each.sound)};
            const Times times = timesOf(play(song, sounds));
            const Tail tail = tailsAt({tempo, 0}, {{0, note()}, {8, PatternBreak{}}}, sounds).at(0);
            const auto isRight = [](double place, std::size_t tick) {
                return std::abs(place * ticksPerStep - static_cast<double>(tick)) < 0.01;
            };
            CHECK(isRight(tail.loudFrom, times.loudFrom));
            CHECK(isRight(tail.loudTo, times.loudTo));
            CHECK(isRight(tail.end, times.end));
        }
}

TEST_CASE("the tails of any pattern are as loud and as long as what the real sequencer and voice play")
{
    std::mt19937 random(2);
    for (int round = 0; round < 60; ++round) {
        CAPTURE(round);
        std::vector<InstrumentSound> sounds;
        while (sounds.size() < 4)
            sounds.push_back(soundWith(anySettingsInWholeTicks(random)));
        Pattern pattern{.id = lowestPatternId};
        const TrackSlots& track = pattern.slots[0] = anyTrack(random, static_cast<int>(sounds.size()));
        for (int other = 1; other < tracksInPattern; ++other)
            pattern.slots[static_cast<std::size_t>(other)][static_cast<std::size_t>(8 * other + random() % 8)] =
                PatternBreak{};
        const EndSteps ends = endSteps(pattern.slots);
        REQUIRE(ends.count() >= 3);
        Song song = songOf(pattern);
        song.tempo = Tempo{tempos[random() % tempos.size()]};
        song.shuffle = Shuffle{std::array{0, 100, static_cast<int>(random() % 101)}[random() % 3]};

        std::map<int, std::vector<double>> playedIn; // One playback for each stretch between two ENDs.
        const auto heardIn = [&](int segmentStart) -> const std::vector<double>& {
            if (!playedIn.contains(segmentStart)) {
                Pattern segment = pattern;
                for (TrackSlots& slots : segment.slots) {
                    for (int step = 0; step < segmentStart; ++step)
                        slots[static_cast<std::size_t>(step)] = Empty{};
                    if (std::holds_alternative<PatternBreak>(slots[static_cast<std::size_t>(segmentStart)]))
                        slots[static_cast<std::size_t>(segmentStart)] = Empty{};
                }
                Song stretch = songOf(segment);
                stretch.tempo = song.tempo;
                stretch.shuffle = song.shuffle;
                playedIn.emplace(segmentStart, play(stretch, sounds));
            }
            return playedIn.at(segmentStart);
        };

        for (const Tail& tail : tailsOf(track, ends, sounds, song.tempo, song.shuffle)) {
            CAPTURE(tail.step);
            int segmentStart = 0;
            int segmentEnd = stepCount;
            for (int step = 0; step < stepCount; ++step)
                if (ends[static_cast<std::size_t>(step)]) {
                    if (step <= tail.step)
                        segmentStart = step;
                    else if (segmentEnd == stepCount)
                        segmentEnd = step;
                }
            const std::vector<double>& heard = heardIn(segmentStart);
            int next = tail.step + 1;
            while (next < segmentEnd && std::holds_alternative<Empty>(track[static_cast<std::size_t>(next)]))
                ++next;
            if (next > segmentEnd)
                next = segmentEnd;
            const auto first = static_cast<std::size_t>(stepStartTick(tail.step, song.shuffle));
            const auto last = static_cast<std::size_t>(stepStartTick(next, song.shuffle));
            const std::span<const double> note = std::span(heard).subspan(first, last - first);
            const Times times = timesOf(note);

            const auto placeOf = [&](std::size_t tick) {
                const double ms = exactFrame(static_cast<double>(tick), song.tempo, 1000);
                return placeAfter(tail.step, ms + 1e-9, {song.tempo.value(), song.shuffle.value()});
            };
            const auto isSame = [](double one, double other) { return std::abs(one - other) < 0.00001; };
            CHECK(isSame(tail.end, placeOf(times.end)));
            CHECK(isSame(tail.loudTo - tail.loudFrom, placeOf(times.loudTo) - placeOf(times.loudFrom)));
            if (times.loudTo > 0)
                CHECK(isSame(tail.loudFrom, placeOf(times.loudFrom)));
            int different = 0;
            for (std::size_t tick = 0; tick < note.size(); ++tick)
                different += !isSame(tail.loudnessAt(placeOf(tick)), tick < times.end ? note[tick] : 0);
            CHECK(different == 0);
        }
    }
}

TEST_CASE("a tail ends at whatever comes first, at every tempo and shuffle")
{
    constexpr double never = std::numeric_limits<double>::infinity();
    const auto timeTo = [](double level, double time) { return time * std::log(level) / std::log(0.001); };
    struct Example {
        std::string what;
        Settings settings;
        double lengthInSteps; ///< Before these times begin to count.
        double loudFor;       ///< In milliseconds, down to a tenth.
        double fadedAfter;    ///< Down to 60 dB.
    };
    const std::vector<Example> examples{
        {"rings", {{"sustain", 100.0}}, 0, never, never},
        {"falls to a tenth and stays there", {{"sustain", 10.0}}, 0, never, never},
        {"falls to less than a tenth", {{"attack", 20.0}, {"decay", 240.0}, {"sustain", 5.0}}, 0,
            20 + timeTo(0.05 / 0.95, 240), never},
        {"is held, but hardly heard", {{"attack", 20.0}, {"decay", 240.0}, {"sustain", 0.05}}, 0,
            20 + timeTo(0.0995 / 0.9995, 240), never},
        {"fades by itself", {{"attack", 20.0}, {"decay", 240.0}, {"sustain", 0.0}}, 0, 20 + 80, 20 + 240},
        {"fades before its Length is over",
            {{"attack", 20.0}, {"decay", 240.0}, {"sustain", 0.0}, {"length_ms", 400.0}, {"release", 5000.0}}, 0,
            20 + 80, 20 + 240},
        {"has a Length in ms", {{"length_ms", 100.0}, {"release", 120.0}}, 0, 100 + 40, 100 + 120},
        {"has a Length in steps", {{"length_sync", "on"}, {"length_steps", "2_steps"}, {"release", 120.0}}, 2, 40, 120},
        {"is let go when half as loud", {{"attack", 200.0}, {"length_ms", 100.0}, {"release", 120.0}}, 0,
            100 + timeTo(0.2, 120), 100 + timeTo(0.002, 120)},
    };
    struct Cut {
        Slots slots;
        int step;
        TailEnd kind;
    };
    const std::vector<Cut> cuts{
        {{}, stepCount, TailEnd::endOfPattern},
        {{{6, note()}, {8, Stop{}}}, 6, TailEnd::nextNote},
        {{{6, glideNote()}}, 6, TailEnd::nextNote},
        {{{6, Stop{}}, {8, note()}}, 6, TailEnd::stop},
        {{{6, PatternBreak{}}, {8, note()}}, 6, TailEnd::endOfPattern},
    };

    for (const Speed& speed : speeds)
        for (const Example& example : examples)
            for (const Cut& cut : cuts) {
                CAPTURE(speed.tempo);
                CAPTURE(speed.shuffle);
                CAPTURE(example.what);
                CAPTURE(cut.step);
                Slots slots = cut.slots;
                slots[3] = note();
                const Tail tail = tailsAt(speed, slots, {soundWith(example.settings)}).at(0);

                const double length = example.lengthInSteps * 15000 / speed.tempo; // Without the shuffle.
                const auto placeOf = [&](double ms) {
                    return ms == never ? cut.step : std::min<double>(cut.step, placeAfter(3, length + ms, speed));
                };
                CHECK(isNear(tail.end, placeOf(example.fadedAfter)));
                CHECK(isNear(tail.loudTo, placeOf(example.loudFor)));
                CHECK(tail.endedBy == (placeOf(example.fadedAfter) < cut.step ? TailEnd::faded : cut.kind));
            }
}

TEST_CASE("the end of the pattern can also come from another track")
{
    const TrackSlots track = trackWith({{3, note()}, {8, glideNote(2)}, {12, Stop{}}});
    const std::vector sounds{soundWith({}), soundWith({{"sustain", 0.0}, {"decay", 250.0}})};
    EndSteps ends;
    ends.set(6);
    const std::vector<Tail> tails = tailsOf(track, ends, sounds, Tempo{120}, Shuffle{0});
    REQUIRE(tails.size() == 2);
    CHECK(tails[0].end == 6);
    CHECK(tails[0].endedBy == TailEnd::endOfPattern);
    // Nothing rings on after it, so the glide note there starts a sound of its own.
    CHECK(isNear(tails[1].end, 10.008)); // 1 ms of Attack and 250 ms of Decay.
    CHECK(tails[1].endedBy == TailEnd::faded);
}

TEST_CASE("the ENDs of all tracks are collected once each, in order")
{
    Pattern pattern{.id = lowestPatternId};
    pattern.slots[0] = trackWith({{4, PatternBreak{}}});
    pattern.slots[1] = trackWith({{0, PatternBreak{}}, {12, PatternBreak{}}});
    pattern.slots[2] = trackWith({{12, PatternBreak{}}});
    pattern.slots[3] = trackWith({{31, PatternBreak{}}});
    const EndSteps ends = endSteps(pattern.slots);
    CHECK(ends.count() == 4);
    CHECK(ends[0]);
    CHECK(ends[4]);
    CHECK(ends[12]);
    CHECK(ends[31]);
    const TrackSlots empty{};
    CHECK(endSteps(std::span<const TrackSlots>(&empty, 1)).none());
}

TEST_CASE("a tail stops at the next END on any track, not only the first")
{
    // The Reviewer's example: END at step 4 on one track, END at step 12 on another, held note at step 8 on a third.
    Pattern pattern{.id = lowestPatternId};
    pattern.slots[0] = trackWith({{4, PatternBreak{}}});
    pattern.slots[1] = trackWith({{12, PatternBreak{}}});
    pattern.slots[2] = trackWith({{8, note()}});
    const std::vector sounds{soundWith({{"sustain", 100.0}})};
    const std::vector<Tail> tails = tailsOf(pattern.slots[2], endSteps(pattern.slots), sounds, Tempo{120}, Shuffle{0});
    REQUIRE(tails.size() == 1);
    CHECK(tails[0].end == 12);
    CHECK(tails[0].endedBy == TailEnd::endOfPattern);
    CHECK(tails[0].loudnessAt(11.9) > 0);
    CHECK(tails[0].loudnessAt(12) == 0);
}

TEST_CASE("an END on the first step, on the last step, or twice on one step cuts tails")
{
    Pattern pattern{.id = lowestPatternId};
    pattern.slots[0] = trackWith({{0, PatternBreak{}}, {4, note()}, {16, note()}, {20, note()}});
    pattern.slots[1] = trackWith({{31, PatternBreak{}}});
    pattern.slots[2] = trackWith({{16, PatternBreak{}}});
    pattern.slots[3] = trackWith({{16, PatternBreak{}}});
    const EndSteps ends = endSteps(pattern.slots);
    CHECK(ends.count() == 3);
    CHECK(ends[0]);
    CHECK(ends[16]);
    CHECK(ends[31]);
    CHECK_FALSE(ends[1]);
    const std::vector sounds{soundWith({{"sustain", 100.0}})};
    const std::vector<Tail> tails = tailsOf(pattern.slots[0], ends, sounds, Tempo{120}, Shuffle{0});
    REQUIRE(tails.size() == 3);
    CHECK(tails[0].step == 4);
    CHECK(tails[0].end == 16);
    CHECK(tails[0].endedBy == TailEnd::endOfPattern);
    CHECK(tails[1].step == 16); // An END on its own step does not cut the note there.
    CHECK(tails[1].end == 20);
    CHECK(tails[1].endedBy == TailEnd::nextNote);
    CHECK(tails[2].step == 20);
    CHECK(tails[2].end == 31);
    CHECK(tails[2].endedBy == TailEnd::endOfPattern);

    Pattern threeEnds{.id = lowestPatternId};
    threeEnds.slots[0] = trackWith({{0, PatternBreak{}}});
    threeEnds.slots[1] = trackWith({{0, PatternBreak{}}});
    threeEnds.slots[2] = trackWith({{31, PatternBreak{}}});
    const EndSteps three = endSteps(threeEnds.slots);
    CHECK(three.count() == 2);
    CHECK(three[0]);
    CHECK(three[31]);
}

TEST_CASE("a glide note right after the second END is a normal note")
{
    Pattern pattern{.id = lowestPatternId};
    pattern.slots[0] = trackWith({{4, PatternBreak{}}});
    pattern.slots[1] = trackWith({{12, PatternBreak{}}});
    pattern.slots[2] = trackWith({{8, note(1)}, {13, glideNote(2)}});
    const std::vector sounds{
        soundWith({{"sustain", 100.0}}), soundWith({{"sustain", 0.0}, {"decay", 100.0}, {"release", 10.0}})};
    const std::vector<Tail> tails = tailsOf(pattern.slots[2], endSteps(pattern.slots), sounds, Tempo{120}, Shuffle{0});
    REQUIRE(tails.size() == 2);
    CHECK(tails[0].end == 12);
    CHECK(tails[0].endedBy == TailEnd::endOfPattern);
    CHECK(tails[1].step == 13);
    CHECK(tails[1].endedBy == TailEnd::faded);
    CHECK(isNear(tails[1].end, 13.808)); // 1 ms of Attack and 100 ms of Decay.
}

TEST_CASE("a Length that ends between two ticks is over at that moment")
{
    // 10 ms are 5.33 ticks. With this Attack, letting go only at the next tick would fill slot 1 too.
    const InstrumentSound sound =
        soundWith({{"attack", 74.0}, {"sustain", 100.0}, {"release", 10000.0}, {"length_ms", 10.0}});
    PlayedLoudness played(sound, 48000, framesPerStep(Tempo{40}, 48000));
    float middleOfSlot1 = 0;
    for (int frame = 0; frame < 27000; ++frame)
        middleOfSlot1 = played.next();
    const Tail tail = tailsAt({40, 0}, {{0, note()}}, {sound}).at(0);
    CHECK(tail.loudnessAt(1.5) == doctest::Approx(middleOfSlot1).epsilon(0.0001));
    CHECK_FALSE(tail.fills(1));
}

TEST_CASE("a glide note at the moment a Length is over may take either sound")
{
    // The Reviewer's example: 101 BPM, 68% shuffle, 199 ms Length and 44.1 kHz.
    const Settings first{{"attack", 1.0}, {"sustain", 100.0}, {"release", 10000.0}, {"length_ms", 199.0}};
    const Settings second{{"attack", 1.0}, {"decay", 10.0}, {"sustain", 0.0}, {"release", 10.0}};
    const InstrumentSound firstSound = soundWith(first);
    const InstrumentSound secondSound = soundWith(second);
    Pattern pattern{.id = lowestPatternId};
    pattern.slots[0] = trackWith({{0, note(1)}, {1, glideNote(2)}});
    Song song = songOf(pattern);
    song.tempo = Tempo{101};
    song.shuffle = Shuffle{68};
    const double oneStep = framesPerStep(song.tempo, 44100);

    // The sequencer around the loop rounds the start of each step to a sample, so the real voice holds in some
    // rounds and not in others.
    Sequencer sequencer(44100);
    PlayOptions options;
    options.loopPattern = true;
    sequencer.setOptions(options);
    sequencer.play(startOfSong(song));
    std::vector<NoteEvent> events;
    sequencer.render(song, static_cast<int>(44100 * 4.76 * 20), events);
    int firstFrame = 0;
    int held = 0;
    int rounds = 0;
    for (const NoteEvent& event : events) {
        if (event.track != 0)
            continue;
        const auto* start = std::get_if<NoteStart>(&event.action);
        if (!start)
            continue;
        if (!start->note.glide) {
            firstFrame = event.frame;
            continue;
        }
        RealVoice voice(44100, oneStep);
        voice.start(firstSound);
        for (int frame = firstFrame; frame < event.frame; ++frame)
            voice.next();
        held += voice.isHeld();
        ++rounds;
    }
    CAPTURE(held);
    CAPTURE(rounds);
    CHECK(rounds == 20);
    CHECK(held > 0);
    CHECK(held < rounds);

    // The tail shows one of the two: the first sound still held, or a new note of the second.
    const std::vector sounds{firstSound, secondSound};
    const std::vector<Tail> tails = tailsOf(pattern.slots[0], endSteps(pattern.slots), sounds, song.tempo, song.shuffle);
    REQUIRE(tails.size() == 2);
    CHECK(tails[0].end == 1);
    const double level = tails[1].loudnessAt(1.5);
    if (tails[1].end == stepCount) {
        CHECK(tails[1].endedBy == TailEnd::endOfPattern);
        CHECK(level > 0.5);
    } else {
        CHECK(tails[1].endedBy == TailEnd::faded);
        CHECK(tails[1].end < 2);
        CHECK(level < 0.5);
    }
}

TEST_CASE("a short note with a long Release fills the slots that the real voice does")
{
    struct Example {
        double attack;
        double length;
        std::uint32_t slots;
    };
    for (const auto& [attack, length, slots] : {Example{8, 11, 0x1}, Example{11, 12, 0x3f}}) {
        CAPTURE(attack);
        const InstrumentSound sound = soundWith({{"attack", attack}, {"length_ms", length}, {"decay", 10.0},
            {"sustain", 0.0}, {"release", 10000.0}});
        CHECK(playedSlots(playedLoudFrames(sound, 40, 48000), 40, 0, 48000) == slots);
        CHECK(modelFilledSlots(sound, 40, 0) == slots);
    }
}

TEST_CASE("the chip and the real voice differ in at most one slot of a note")
{
    const auto differentSlots = [](const InstrumentSound& sound, const LoudFrames& loud, int tempo, int shuffle,
                                    double rate) {
        return std::popcount(modelFilledSlots(sound, tempo, shuffle) ^ playedSlots(loud, tempo, shuffle, rate));
    };

    SUBCASE("at the corners of the controls")
    {
        for (const int tempo : {40, 120, 280}) {
            std::vector<Settings> all = cornerSounds(tempo);
            std::ranges::copy(shortNotes(), std::back_inserter(all));
            for (std::size_t index = 0; index < all.size(); ++index)
                for (const double rate : {44100.0, 48000.0}) {
                    const InstrumentSound sound = soundWith(all[index]);
                    const LoudFrames loud = playedLoudFrames(sound, tempo, rate);
                    for (const int shuffle : {0, 75}) {
                        CAPTURE(tempo);
                        CAPTURE(index);
                        CAPTURE(rate);
                        CAPTURE(shuffle);
                        CHECK(differentSlots(sound, loud, tempo, shuffle, rate) <= 1);
                    }
                }
        }
    }

    SUBCASE("with any settings")
    {
        std::mt19937 random(3);
        for (int count = 0; count < 300; ++count) {
            CAPTURE(count);
            const auto [settings, tempo, shuffle, rate] = anyNote(random);
            const InstrumentSound sound = soundWith(settings);
            CHECK(differentSlots(sound, playedLoudFrames(sound, tempo, rate), tempo, shuffle, rate) <= 1);
        }
    }
}

TEST_CASE("the quick way to the slots of a chip gives those that the tails fill")
{
    std::vector<InstrumentSound> sounds;
    std::ranges::transform(builtInPresets(), std::back_inserter(sounds),
        [](const Preset& each) { return InstrumentSound(each.sound); });
    for (const Settings& settings : cornerSounds(120))
        sounds.push_back(soundWith(settings));
    std::mt19937 random(5);
    while (sounds.size() < 98)
        sounds.push_back(soundWith(random() % 2 == 0 ? anyNote(random).settings : anySettings(random)));

    std::vector<Speed> all(speeds.begin(), speeds.end());
    all.push_back({120, 75}); // Where the middle of a slot lies between two ticks.
    const auto check = [&](const TrackSlots& track, const EndSteps& ends) {
        for (const auto& [tempo, shuffle] : all) {
            CAPTURE(tempo);
            CAPTURE(shuffle);
            FilledSlots filled;
            for (const Tail& tail : tailsOf(track, ends, sounds, Tempo{tempo}, Shuffle{shuffle}))
                for (int slot = 0; slot < stepCount; ++slot)
                    if (tail.fills(slot))
                        filled.at(static_cast<std::size_t>(slot)) = tail.step;
            CHECK(filledSlotsOn(track, ends, sounds, Tempo{tempo}, Shuffle{shuffle}) == filled);
        }
    };
    SUBCASE("for each sound alone")
    {
        for (int instrument = 1; instrument <= static_cast<int>(sounds.size()); ++instrument) {
            CAPTURE(instrument);
            check(trackWith({{0, note(instrument)}}), {});
            check(trackWith({{1, note(instrument)}, {4, glideNote()}, {20, Stop{}}}), {});
        }
    }
    SUBCASE("for any track")
    {
        for (int round = 0; round < 400; ++round) {
            CAPTURE(round);
            const std::array tracks{anyTrack(random, 98), anyTrack(random, 98)}; // Number 99 has no sound here.
            check(tracks[0], endSteps(tracks));
        }
    }
}

TEST_CASE("the filled slots are the same fixed numbers on Windows and Mac")
{
    // Built-in sounds in builtInPresets() order, then 40, 120, 280 BPM, then shuffle 0 and 75.
    // Bit n is set when slot n counts.
    constexpr std::array<std::uint32_t, 126> builtInSlots{{
        0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff,
        0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff,
        0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff,
        0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff,
        0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff,
        0xffffffff, 0xffffffff, 0x00000001, 0x00000001, 0x00000003, 0x00000001, 0x0000000f, 0x0000000f,
        0x00000001, 0x00000001, 0x0000000f, 0x0000000f, 0x000001ff, 0x000001ff, 0xffffffff, 0xffffffff,
        0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff,
        0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff,
        0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff,
        0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff,
        0xffffffff, 0xffffffff, 0x00000001, 0x00000001, 0x00000003, 0x00000001, 0x0000000f, 0x0000000f,
        0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000007, 0x00000007, 0x00000001, 0x00000001,
        0x00000001, 0x00000001, 0x00000003, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000003, 0x00000001, 0x0000000f, 0x0000000f,
        0x00000003, 0x00000003, 0x0000007f, 0x0000003f, 0x0000ffff, 0x00007fff,
    }};
    std::size_t index = 0;
    for (const Preset& each : builtInPresets()) {
        CAPTURE(each.sound.name);
        for (const int tempo : {40, 120, 280}) {
            CAPTURE(tempo);
            for (const int shuffle : {0, 75}) {
                CAPTURE(shuffle);
                CHECK(modelFilledSlots(InstrumentSound(each.sound), tempo, shuffle) == builtInSlots[index]);
                ++index;
            }
        }
    }
    CHECK(index == builtInSlots.size());

    // cornerSounds(tempo) order for 40, 120, 280 BPM, then shuffle 0 and 75.
    constexpr std::array<std::uint32_t, 360> cornerSlots{{
        0x000001ff, 0x000001ff, 0x000001ff, 0x000001ff, 0x000001ff, 0x000001ff, 0x000001ff, 0x000001ff,
        0x000001ff, 0x000001ff, 0x000001ff, 0x000001ff, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x0000001f, 0x0000001f, 0x0000007f, 0x0000007f, 0x000001ff, 0x000001ff, 0x000001ff, 0x000001ff,
        0x000001ff, 0x000001ff, 0x000001ff, 0x000001ff, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x00000001, 0x00000001, 0x0000003f, 0x0000003f, 0x000001ff, 0x000001ff, 0x000001ff, 0x000001ff,
        0x000001ff, 0x000001ff, 0x000001ff, 0x000001ff, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x00000001, 0x00000001, 0x0000001f, 0x0000001f, 0x000001ff, 0x000001ff, 0x000001ff, 0x000001ff,
        0x000001ff, 0x000001ff, 0x000001ff, 0x000001ff, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x00000001, 0x00000001, 0x0000007f, 0x0000007f, 0x000007ff, 0x000007ff, 0x000001ff, 0x000001ff,
        0x000003ff, 0x000003ff, 0x000007ff, 0x000007ff, 0x0000000f, 0x00000007, 0x0000000f, 0x00000007,
        0x0000000f, 0x00000007, 0x0000000f, 0x00000007, 0x0000000f, 0x00000007, 0x0000000f, 0x00000007,
        0x07ffffff, 0x07ffffff, 0x07ffffff, 0x07ffffff, 0x07ffffff, 0x07ffffff, 0x07ffffff, 0x07ffffff,
        0x07ffffff, 0x07ffffff, 0x07ffffff, 0x07ffffff, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x07ffffff, 0x07ffffff, 0x07ffffff, 0x07ffffff, 0x07ffffff, 0x07ffffff, 0x07ffffff, 0x07ffffff,
        0x07ffffff, 0x07ffffff, 0x07ffffff, 0x07ffffff, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x07ffffff, 0x07ffffff, 0x07ffffff, 0x07ffffff, 0x07ffffff, 0x07ffffff, 0x07ffffff, 0x07ffffff,
        0x07ffffff, 0x07ffffff, 0x07ffffff, 0x07ffffff, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x07ffffff, 0x07ffffff, 0x07ffffff, 0x07ffffff, 0x07ffffff, 0x07ffffff, 0x07ffffff, 0x07ffffff,
        0x07ffffff, 0x07ffffff, 0x07ffffff, 0x07ffffff, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x00000001, 0x00000001, 0x0003ffff, 0x0003ffff, 0x1fffffff, 0x0fffffff, 0x07ffffff, 0x07ffffff,
        0x0fffffff, 0x07ffffff, 0x1fffffff, 0x0fffffff, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff,
        0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff,
        0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff,
        0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff,
        0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x00000001, 0x00000001, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff,
        0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
    }};
    index = 0;
    for (const int tempo : {40, 120, 280})
        for (const Settings& settings : cornerSounds(tempo)) {
            for (const int shuffle : {0, 75}) {
                CAPTURE(tempo);
                CAPTURE(shuffle);
                CAPTURE(index);
                CHECK(modelFilledSlots(soundWith(settings), tempo, shuffle) == cornerSlots[index]);
                ++index;
            }
        }
    CHECK(index == cornerSlots.size());
}

TEST_CASE("stops never count and the slot of the note always does")
{
    const TrackSlots track = trackWith({{0, note()}, {2, Stop{}}});
    const std::vector faintSound{soundWith({{"attack", 5000.0}})};
    const Tail faint = tailsOf(track, endSteps(std::span<const TrackSlots>(&track, 1)), faintSound, Tempo{280}, Shuffle{0})
                           .at(0);
    CHECK(faint.loudnessAt(0.5) < 0.1);
    CHECK(faint.fills(0));
    CHECK_FALSE(faint.fills(2));

    const std::vector loudSounds{soundWith({{"sustain", 100.0}})};
    const Tail loud = tailsOf(track, endSteps(std::span<const TrackSlots>(&track, 1)), loudSounds, Tempo{120}, Shuffle{0})
                          .at(0);
    CHECK(loud.fills(0));
    CHECK(loud.fills(1));
    CHECK_FALSE(loud.fills(2));
}

TEST_CASE("the tail of a run goes on to what ends its note, as loud as each of its pitches gets")
{
    struct Example {
        Settings settings;
        std::string speed;
        double loudness;
    };
    const Settings pluck{{"decay", 10.0}, {"sustain", 0.0}}, brief{{"length_ms", 15.0}, {"release", 10.0}};
    const Settings slow{{"attack", 1000.0}}; // A quarter of it is over after 2 steps.
    const std::string eighths = "1_per_2_steps", fastest = "8_per_step";
    for (const auto& [settings, speed, loudness] :
        {Example{pluck, eighths, 1}, Example{pluck, fastest, 1}, Example{brief, eighths, 1}, Example{brief, fastest, 1},
            Example{slow, eighths, 0.25}, Example{slow, fastest, 0.0156}}) {
        CAPTURE(speed);
        CAPTURE(loudness);
        Settings plain = settings;
        plain["arpeggio_speed"].value = speed;
        Settings chord = plain;
        chord["arpeggio"] = "on";
        chord["arpeggio_2"] = 7.0;
        const std::vector sounds{soundWith(plain), soundWith(chord)};
        Note withChord;
        withChord.arp.emplace().set(1, 7);
        for (const Slot& first : {Slot{withChord}, note(2)})
            for (const auto& [last, kind] : {std::pair(Slot{Stop{}}, TailEnd::stop),
                     std::pair(note(), TailEnd::nextNote), std::pair(Slot{PatternBreak{}}, TailEnd::endOfPattern)}) {
                const Slots slots{{2, first}, {20, last}};
                const Tail tail = tailsAt({120, 0}, slots, sounds).at(0);
                CHECK(tail.end == 20);
                CHECK(tail.endedBy == kind);
                for (const double place : {4.5, 11.0, 19.9})
                    CHECK(tail.loudnessAt(place) == doctest::Approx(loudness).epsilon(0.01));
                const TrackSlots track = trackWith(slots);
                const FilledSlots filled =
                    filledSlotsOn(track, endSteps(std::span(&track, 1)), sounds, Tempo{120}, Shuffle{0});
                for (int slot = 4; slot < 20; ++slot)
                    CHECK(filled.at(static_cast<std::size_t>(slot)).has_value() == (loudness > 0.1));
            }
    }
}

TEST_CASE("pitches that sound at once, and an arp note with only one, have the tail of a plain note")
{
    const Settings pluck{{"decay", 300.0}, {"sustain", 0.0}};
    Settings atOnce = pluck;
    atOnce.insert({{"arpeggio", "on"}, {"arpeggio_2", 7.0}, {"arpeggio_speed", "all_at_once"}});
    Note alone;
    alone.arp.emplace();
    const Tail plain = tailsAt({120, 0}, {{0, note()}}, {soundWith(pluck)}).at(0);
    CHECK(plain.endedBy == TailEnd::faded);
    CHECK(tailsAt({120, 0}, {{0, note()}}, {soundWith(atOnce)}).at(0) == plain);
    CHECK(tailsAt({120, 0}, {{0, alone}}, {soundWith(pluck)}).at(0) == plain);
}

TEST_CASE("a glide note goes on with a run also in a gap, but a plain one only with a pitch that is held")
{
    // At 120 beats a minute, a pitch sounds for 0.8 of its two steps.
    const std::vector sounds{soundWith({{"length_ms", 100.0}, {"release", 10.0}, {"arpeggio_speed", "1_per_2_steps"}}),
        soundWith({{"decay", 10.0}, {"sustain", 0.0}})};
    Note chord;
    chord.arp.emplace().set(1, 7);
    Note glidingChord = chord;
    glidingChord.glide = true;
    const auto tailOfSecond = [&](const Slot& first, int step, const Slot& second) {
        return tailsAt({120, 0}, {{0, first}, {step, second}}, sounds).at(1);
    };
    for (const int step : {1, 2}) {
        CAPTURE(step);
        const Tail run = tailOfSecond(chord, step, glidingChord);
        CHECK(run.end == stepCount);
        CHECK(run.loudnessAt(step) == doctest::Approx(1)); // Nothing begins there.
    }
    CHECK(tailOfSecond(chord, 1, glideNote(2)).loudnessAt(1) == 0); // In the gap, a sound of its own.
    const Tail held = tailOfSecond(chord, 4, glideNote(2)); // The third pitch begins there, and none comes after it.
    CHECK(held.loudnessAt(4.7) == doctest::Approx(1));
    CHECK(isNear(held.loudTo, 4.8 + 0.08 / 3));

    CHECK(tailOfSecond(note(), 1, glidingChord).loudnessAt(1) == 0); // The Length of the first note was over.
    CHECK(tailOfSecond(note(), 1, glidingChord).end == stepCount);
}

TEST_CASE("after a glide from a plain note into a run, the first pitch is as loud as that note was")
{
    Note glidingChord;
    glidingChord.glide = true;
    glidingChord.arp.emplace().set(1, 7);
    const auto tailOfRun = [&](Settings settings, int step) { // At 120 beats a minute, a step takes 125 ms.
        settings["arpeggio_speed"] = "1_per_2_steps";
        return tailsAt({120, 0}, {{0, note()}, {step, glidingChord}}, {soundWith(settings)}).at(1);
    };
    const Tail half = tailOfRun({{"decay", 10.0}, {"sustain", 50.0}}, 4);
    CHECK(half.loudnessAt(4) == doctest::Approx(0.5).epsilon(0.01));
    CHECK(half.loudnessAt(5.9) == doctest::Approx(0.5).epsilon(0.01));
    CHECK(half.loudnessAt(6.1) == doctest::Approx(1)); // The second pitch has an Attack of its own.

    const Tail rising = tailOfRun({{"attack", 1000.0}}, 5);
    CHECK(rising.loudnessAt(6) == doctest::Approx(6.0 / 8).epsilon(0.01));
    CHECK(rising.loudnessAt(9) == doctest::Approx(2.0 / 8).epsilon(0.01));
}

TEST_CASE("a glide within a run starts the Length of the pitch that sounds again")
{
    const std::vector sounds{soundWith({{"length_sync", "on"}, {"length_steps", "1.5_steps"}, {"release", 10.0},
        {"arpeggio_speed", "1_per_4_steps"}})};
    Note chord;
    chord.arp.emplace().set(1, 7);
    Note glidingChord = chord;
    glidingChord.glide = true;
    for (const int turn : {0, 4}) {
        CAPTURE(turn);
        const Tail last =
            tailsAt({120, 0}, {{0, chord}, {turn + 1, glidingChord}, {turn + 2, glideNote()}}, sounds).at(2);
        CHECK(last.loudnessAt(turn + 2) == doctest::Approx(1)); // Nothing begins there.
        CHECK(isNear(last.loudTo, turn + 3.5 + 0.08 / 3));
    }
}

TEST_CASE("a note without an instrument has an empty tail and still ends the one before")
{
    const std::vector<Tail> tails = tailsAt({120, 0}, {{0, note()}, {4, note(2)}, {8, glideNote()}}, {soundWith({})});
    REQUIRE(tails.size() == 3);
    CHECK(tails[0].end == 4);
    CHECK(tails[1].step == 4);
    CHECK(tails[1].end == 4);
    CHECK(tails[1].loudnessAt(4) == 0);
    CHECK(tails[1].fills(4));
    CHECK_FALSE(tails[1].fills(5));
    CHECK(tails[2].loudnessAt(9) == 1);
}

TEST_CASE("a Kick fills one slot of its chip and a Cymbal seven, at 120 beats a minute")
{
    struct Example {
        std::string name;
        int tempo;
        double end;
        double loudTo;
        int filled;
    };
    for (const auto& [name, tempo, end, loudTo, filled] : {Example{"Kick", 40, 1.203, 0.403, 1},
             Example{"Kick", 120, 3.608, 1.208, 1}, Example{"Kick", 280, 8.419, 2.819, 3},
             Example{"Cymbal", 40, 6.669, 2.225, 2}, Example{"Cymbal", 120, 20.008, 6.675, 7},
             Example{"Cymbal", 280, 32, 15.574, 16}}) {
        CAPTURE(name);
        CAPTURE(tempo);
        const Tail tail = tailsAt({tempo, 0}, {{0, note()}}, {preset(name)}).at(0);
        CHECK(std::abs(tail.end - end) < 0.006);
        CHECK(std::abs(tail.loudTo - loudTo) < 0.006);
        int slots = 0;
        for (int step = 0; step < stepCount; ++step)
            slots += tail.fills(step);
        CHECK(slots == filled);
    }
}

TEST_CASE("a slow Attack fills the slot of its note, and others only once it is loud enough")
{
    const Tail choir = tailsAt({120, 0}, {{0, note()}}, {preset("Slow Choir")}).at(0); // 400 ms are 3.2 steps.
    CHECK(isNear(choir.loudFrom, 0.32));
    CHECK(choir.loudnessAt(1.6) == doctest::Approx(0.5).epsilon(0.01));
    CHECK(choir.loudnessAt(3.2) == doctest::Approx(1).epsilon(0.01));
    CHECK(choir.loudnessAt(31.9) == doctest::Approx(0.8).epsilon(0.01));
    CHECK(choir.loudnessAt(32) == 0);
    CHECK(choir.loudTo == 32);

    const Tail slower = tailsAt({120, 0}, {{2, note()}}, {soundWith({{"attack", 5000.0}})}).at(0); // 40 steps.
    CHECK(isNear(slower.loudFrom, 6));
    const std::map<int, bool> slots{{1, false}, {2, true}, {3, false}, {5, false}, {6, true}, {31, true}};
    for (const auto& [slot, filled] : slots) {
        CAPTURE(slot);
        CHECK(slower.fills(slot) == filled);
    }
}

TEST_CASE("a tail is as loud as the track sounds, with each kind of glide note")
{
    const Settings slow{{"decay", 1200.0}, {"sustain", 0.0}};
    const Settings quick{{"decay", 60.0}, {"sustain", 0.0}};
    const Settings between{{"decay", 200.0}, {"sustain", 0.0}};
    const Settings brief{{"length_sync", "on"}, {"length_steps", "2_steps"}, {"release", 100.0}};
    const Settings nearly{{"decay", 500.0}, {"sustain", 0.0}, {"length_ms", 249.5}}; // 2 steps are 250 ms.
    const Settings other{{"decay", 500.0}, {"sustain", 40.0}};
    struct Example {
        std::string what;
        Settings first;
        int glideStep;
    };
    for (const auto& [what, first, glideStep] : {
             Example{"it goes on with the sound that is held", slow, 2},
             Example{"nothing is left, so it is a note of its own", quick, 2},
             Example{"what it goes on with has faded, but not ended", between, 2},
             Example{"it comes right at the end of the Length, which starts again", brief, 2},
             Example{"it comes when the Length is over", brief, 5},
             Example{"it comes half a millisecond after the Length", nearly, 2},
         }) {
        CAPTURE(what);
        const auto soundOf = [](Settings settings) {
            settings["waveform"] = "sine";
            settings["cutoff"] = 18000.0;
            settings.insert({"release", 10.0});
            return settings;
        };
        constexpr Pitch high{108};
        Recorder recorder({soundOf(first), soundOf(other)});
        recorder.start({.pitch = high});
        recorder.record(static_cast<int>(glideStep * stepFrames));
        recorder.start({.pitch = high, .instrument = InstrumentNumber{2}, .glide = true}, glideStep);
        recorder.record(static_cast<int>(4 * stepFrames));
        Recorder full({soundOf({})});
        full.start({.pitch = high});
        full.record(static_cast<int>(stepFrames));
        const double fullPower = powerOf(full.sound(0.05, 0.05));

        const std::vector sounds{soundWith(soundOf(first)), soundWith(soundOf(other))};
        const std::vector<Tail> tails = tailsAt({120, 0}, {{0, note()}, {glideStep, glideNote(2)}}, sounds);
        REQUIRE(tails.size() == 2);
        for (double place = 0.125; place < glideStep + 4; place += 0.25) { // Not where a sound begins or is let go.
            CAPTURE(place);
            constexpr double stepSeconds = 0.125, window = 0.004;
            const double heard = powerOf(recorder.sound(place * stepSeconds - window / 2, window)) / fullPower;
            const Tail& tail = tails[place < glideStep ? 0 : 1];
            CHECK(std::abs(heard - static_cast<double>(tail.loudnessAt(place))) < 0.02);
        }
    }
}
