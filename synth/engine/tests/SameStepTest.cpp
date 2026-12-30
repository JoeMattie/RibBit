// An automation note and a note on the same step: the note begins with the new sound, though faders and effects take a
// moment to get to it. Most tests compare with a song that has had the new settings from its beginning.

#include "synth/engine/tests/AutomationRig.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

/// Its only pattern is empty. The first sound is a short one, and the second one holds.
Song emptySong()
{
    Song song = makeNewSong();
    song.instruments.resize(2, song.instruments.front());
    for (Instrument& instrument : song.instruments)
        instrument.sound = Identity();
    song.instruments[0].controls = {{"waveform", "saw"}, {"decay", 60.0}, {"sustain", 0.0}, {"release", 10.0}};
    song.instruments[1].controls = {{"waveform", "saw"}, {"cutoff", 900.0}};
    return song;
}

/// As the song would sound if it had been like that from the start.
Song always(const Song& song, const Settings& settings)
{
    return setByHand(withoutAutomation(song), settings);
}

/// The level of the first 100 ms of sound, in dB.
double levelOfFirstNote(const Song& song)
{
    const std::vector<float> sound = played(song, 5 * static_cast<int>(sampleRate));
    const auto first = std::ranges::find_if(sound, [](float sample) { return sample != 0; });
    REQUIRE(sound.end() - first > 9600);
    double sum = 0;
    for (auto sample = first; sample != first + 9600; ++sample)
        sum += double{*sample} * *sample;
    return 10 * std::log10(sum);
}

} // namespace

TEST_CASE("a short note on the step of a change is as loud as the same note one step later")
{
    Song song = emptySong();
    Eq eq;
    eq.bands[0].frequency = EqFrequency{EqFrequency::highest}; // A shelf, so it takes all tones down.
    song.effects[0] = eq;
    song.tracks[0].sends[0] = Volume{100};
    int step = 9;
    SUBCASE("at 120 beats a minute") {}
    SUBCASE("at 40") { song.tempo = Tempo{40}; }
    SUBCASE("at 280") { song.tempo = Tempo{Tempo::highest}; }
    SUBCASE("after the shortest step that there is")
    {
        song.tempo = Tempo{Tempo::highest};
        song.shuffle = Shuffle{Shuffle::highest};
        step = 10;
    }
    const auto levelWithNoteOn = [&song](int stepOfNote) {
        Song with = song;
        with.patterns[0].at({0, stepOfNote}) = Note{.pitch = Pitch{45}};
        return levelOfFirstNote(with);
    };
    const double unchanged = levelWithNoteOn(step);
    song.patterns[0].automation[{1, step}].changes = {{"effect.1.eq.band.1.gain", -18.0}};
    const double later = levelWithNoteOn(step + 1);
    CHECK(later < unchanged - 15);
    CHECK(std::abs(levelWithNoteOn(step) - later) < 1);
}

namespace {

using Changes = std::vector<std::pair<std::string, ControlValue>>;

/// Each setting of this effect, with another value.
void addOtherValues(Changes& all, const std::string& place, const Effect& effect)
{
    for (const EffectControl& control : effectControls())
        if (const auto now = control.valueIn(effect)) {
            // Turn Chance all the way down so a missed fill never depends on the slot.
            const int other = control.setting == "chance" ? 0 : (control.lowest + control.highest + 1) / 2;
            all.emplace_back(place + std::string(control.kind) + "." + std::string(control.setting),
                control.stored(control.words.size() == 2 ? 1 - *now : other));
        }
}

/// One of every kind that can stand in the rack, set so that a change of each setting is heard.
std::vector<Effect> oneOfEach()
{
    Eq eq;
    for (EqBand& band : eq.bands) {
        band.type = EqBand::Type::bell;
        band.gain = EqGain{12};
    }
    return {Delay{}, Reverb{}, eq, Compressor{.threshold = CompressorThreshold{-30}},
        TrackFilter{.cutoff = Cutoff{2000}, .wobble = Wobble{50}, .follow = Follow{40}},
        // The pumper goes down in the middle of the note.
        Pumper{.speed = PumperSpeed{35}, .shape = PumperShape{20}, .shift = PumperShift{30}},
        TubeDrive{.tone = TubeDriveTone{90}, .volume = TubeDriveVolume{6}},
        Amp{.gain = AmpGain{80},
            .bass = AmpBass{20},
            .mid = AmpMid{80},
            .treble = AmpTreble{20},
            .volume = AmpVolume{6}},
        Gate{}, Tremolo{}, Fuzz{.tone = FuzzTone{90}, .volume = FuzzVolume{6}}, Crusher{},
        Vinyl{},
        Distortion{.gain = DistortionGain{80},
            .bass = DistortionBass{20},
            .treble = DistortionTreble{20},
            .scoop = DistortionScoop{60},
            .sweetSpot = DistortionSweetSpot{300},
            .volume = DistortionVolume{6},
            .magic = DistortionMagic{75},
            .ball = Distortion::Ball::roll,
            .sync = true,
            .steps = DistortionSteps{4},
            .speed = DistortionSpeed{35}},
        Stutter{.length = StutterLength{7},
            .every = StutterEvery{2},
            .pitch = StutterPitch{3},
            .fade = StutterFade{-40},
            .slowDown = StutterSlow{20},
            .mix = EffectMix{80}},
        RingMod{.frequency = RingModFrequency{300},
            .transpose = RingModTranspose{5},
            .wave = RingModWave{25},
            .direction = RingMod::Direction::both,
            .wobble = RingModWobble{40},
            .sync = false,
            .steps = RingModSteps{4},
            .speed = RingModSpeed{350},
            .followNotes = false,
            .mix = RingModMix{75}},
        Chorus{.sync = true,
            .steps = ChorusSteps{8},
            .speed = ChorusSpeed{120},
            .depth = ChorusDepth{60},
            .voices = ChorusVoices{3},
            .stereo = ChorusStereo{75},
            .cleanBass = ChorusBass{150},
            .warm = false,
            .mix = ChorusMix{80}},
        Flanger{.sync = true,
            .steps = FlangerSteps{4},
            .speed = FlangerSpeed{120},
            .depth = FlangerDepth{80},
            .delay = FlangerDelay{15},
            .feedback = FlangerFeedback{65},
            .stereo = FlangerStereo{90},
            .mix = FlangerMix{75}},
        TinySpeaker{.size{20}}};
}

/// Changes one after the other on the step of a note, and says how many are heard. Each has to sound as if the song had
/// been like that from the start, except for switches that start a brake or capture a slice.
int heardOnStepOfNote(Song song, const Changes& all)
{
    song.patterns[0].at({0, 9}) = Note{.pitch = Pitch{45}};
    constexpr int frames = 14 * framesInStep;
    const std::vector<float> unchanged = played(song, frames);
    int heard = 0;
    for (const auto& [name, value] : all) {
        CAPTURE(name);
        Song automated = song;
        automated.patterns[0].automation[{1, 9}].changes = {{name, value}};
        const std::vector<float> sound = played(automated, frames);
        const Song changed = always(song, {{name, value}});
        if (name.ends_with(".vinyl.stop") || name.ends_with(".stutter.hold")) {
            // Starting earlier would have finished braking or captured a different slice.
            Recorder live;
            live.player->play({0, 0});
            live.record(*playable(song), 9 * framesInStep);
            live.record(*playable(changed), 5 * framesInStep);
            CHECK(isSame(sound, live.sound));
        } else {
            CHECK(isSame(sound, played(changed, frames)));
        }
        heard += sound == unchanged ? 0 : 1;
    }
    return heard;
}

} // namespace

TEST_CASE("whatever an automation note changes in the mixer, a note on its step has it from its first sample on")
{
    const std::vector<Effect> effects = oneOfEach();
    int count = 0;
    int heard = 0;
    for (std::size_t first = 0; first < effects.size(); first += effectPlaceCount) { // They are too many for one rack.
        Song song = emptySong();
        song.instruments[0].controls["pan"] = 40.0; // Stereo, so Middle and Sides of an EQ are heard too.
        Changes all{{"track.1.volume", 20.0}, {"track.1.mute", "on"}, {"track.2.solo", "on"}, {"master.volume", 20.0},
            {"group.1.volume", 20.0}, {"group.1.mute", "on"}, {"group.2.solo", "on"}};
        for (std::size_t place = 0; place < song.effects.size() && first + place < effects.size(); ++place) {
            const std::string number = std::to_string(place + 1);
            song.effects[place] = effects[first + place];
            song.tracks[0].sends[place] = Volume{60};
            all.emplace_back("track.1.send_" + number, place % 2 == 0 ? 0.0 : 100.0);
            addOtherValues(all, "effect." + number + ".", song.effects[place]);
        }
        count += static_cast<int>(all.size());
        heard += heardOnStepOfNote(song, all);
    }
    // Gap in steps counts only with Sync, the Speeds of filter, pumper, tremolo, distortion, chorus and ring mod only in their
    // active mode, and ring mod transpose only with Follow notes. A Bell has no slope and no shift.
    CHECK(heard >= count - 9 - 2 * Eq::bandCount);
}

TEST_CASE("a note on the step of a change also begins with the volume, MUTE and SOLO of its four tracks")
{
    Song song = emptySong();
    TrackGroupSettings& four = song.trackGroups[0];
    four.volume = Volume{50};
    Changes all{{"track.1.volume", 20.0}, {"track.1.mute", "on"}, {"track.5.solo", "on"}};
    int heard = 3;
    SUBCASE("only the volume") {}
    SUBCASE("SOLO, so the track stays open when another one gets it")
    {
        four.solo = true;
        heard = 2;
    }
    SUBCASE("MUTE, so nothing opens the track")
    {
        four.mute = true;
        song.tracks[0].mute = true;
        all = {{"track.1.volume", 20.0}, {"track.1.mute", "off"}, {"track.1.solo", "on"}};
        heard = 0;
    }
    CHECK(heardOnStepOfNote(song, all) == heard);
}

TEST_CASE("a note also has what an automation note on its step changes for four tracks together")
{
    Song song = emptySong();
    Pattern last{.id = patternWithNumber(1)};
    last.at({0, 9}) = Note{.pitch = Pitch{57}, .instrument = InstrumentNumber{2}};
    song.patterns.push_back(last);
    song.order.front().at(rowCount - 1) = last.id; // On track 13.
    song.patterns[0].at({0, 9}) = Note{.pitch = Pitch{45}};
    std::vector<Settings> ofNotes;
    SUBCASE("in a new song")
    {
        ofNotes = {{{"group.1.volume", 20.0}, {"group.4.volume", 30.0}}, {{"group.1.mute", "on"}},
            {{"group.4.mute", "on"}}, {{"group.1.solo", "on"}}, {{"group.4.solo", "on"}}};
    }
    SUBCASE("beside what the song itself has there")
    {
        song.trackGroups[0] = {.volume = Volume{60}, .mute = true};
        song.trackGroups[3] = {.volume = Volume{70}, .solo = true};
        ofNotes = {{{"track.13.volume", 50.0}, {"track.2.mute", "on"}}, {{"group.4.volume", 30.0}},
            {{"group.4.mute", "on"}}, {{"group.1.mute", "off"}, {"group.4.solo", "off"}}};
    }
    constexpr int frames = 14 * framesInStep;
    const std::vector<float> unchanged = played(song, frames);
    for (const Settings& changes : ofNotes) {
        CAPTURE(changes.begin()->first);
        Song automated = song;
        automated.patterns[0].automation[{1, 9}].changes = changes;
        const std::vector<float> sound = played(automated, frames);
        CHECK(isSame(sound, played(always(song, changes), frames)));
        CHECK(sound != unchanged);
    }
}

TEST_CASE("a note also has what an automation note on its step changes in the effects of Master or of its four tracks")
{
    bool isOnMaster = false;
    SUBCASE("of Master") { isOnMaster = true; }
    SUBCASE("of its four tracks") {}
    std::vector<Effect> effects = oneOfEach();
    effects.push_back(Maximizer{.loudness = MaximizerLoudness{40}});
    int count = 0;
    int heard = 0;
    for (std::size_t number = 0; number < effects.size(); ++number) {
        const std::size_t place = number % (isOnMaster ? masterPlaceCount : groupPlaceCount);
        Song song = emptySong();
        song.instruments[0].controls["pan"] = 40.0; // Stereo, so Middle and Sides of an EQ are heard too.
        (isOnMaster ? song.masterEffects[place] : song.trackGroups[0].effects[place]) = effects[number];
        Changes all;
        const std::string row = isOnMaster ? "master" : "group.1";
        addOtherValues(all, row + ".effect." + std::to_string(place + 1) + ".", effects[number]);
        count += static_cast<int>(all.size());
        heard += heardOnStepOfNote(song, all);
    }
    CHECK(count == static_cast<int>(effectControlCount));
    CHECK(heard >= count - 9 - 2 * Eq::bandCount); // As in the rack.
}

TEST_CASE("an echo that opens on a step gets only the last 5 ms of the note before, and it shuts as late")
{
    const Delay delay{.left = EchoSteps{1}, .right = EchoSteps{1}, .repeats = Repeats{0}};
    Song song = emptySong();
    song.patterns[0].at({0, 0}) = Note{.pitch = Pitch{45}, .instrument = InstrumentNumber{2}}; // It holds.
    std::string control;
    ControlValue open = 100.0, shut = 0.0;
    int later = framesInStep; // Than what goes in.
    SUBCASE("by a send to a delay")
    {
        song.effects[0] = delay;
        control = "track.1.send_1";
    }
    SUBCASE("by a send to a reverb")
    {
        song.effects[0] = Reverb{.length = ReverbLength{ReverbLength::lowest}, .gap = ReverbGap{0}};
        control = "track.1.send_1";
        later = 0;
    }
    SUBCASE("by the switch of a delay")
    {
        song.effects[0] = delay;
        song.tracks[0].sends[0] = Volume{100};
        control = "effect.1.delay.on";
    }
    SUBCASE("by the switch of a delay on Master")
    {
        song.masterEffects[0] = delay;
        control = "master.effect.1.delay.on";
    }
    SUBCASE("by the switch of a delay on four tracks")
    {
        song.trackGroups[0].effects[0] = delay;
        control = "group.1.effect.1.delay.on";
    }
    if (control.ends_with(".on")) {
        open = "on";
        shut = "off";
    }
    song = setByHand(song, {{control, shut}});
    constexpr int frames = 14 * framesInStep;
    const std::vector<float> never = played(song, frames);
    song.patterns[0].automation[{1, 8}].changes = {{control, open}};
    const std::vector<float> opened = played(song, frames);
    song.patterns[0].automation[{1, 11}].changes = {{control, shut}};
    const std::vector<float> both = played(song, frames);
    /// Counts from this step on.
    const auto firstOther = [later](const std::vector<float>& one, const std::vector<float>& other, int step) {
        const auto at = std::ranges::mismatch(one, other).in1;
        REQUIRE(at != one.end());
        const int late = SongPlayer(sampleRate).delayFrames() + later;
        return static_cast<int>(at - one.begin()) / 2 - late - step * framesInStep;
    };
    CHECK(firstOther(never, opened, 8) > -shortlyAhead - 10);
    CHECK(firstOther(opened, both, 11) > -shortlyAhead - 10);
}

namespace {

const Settings changed{{"track.1.volume", 25.0}, {"track.1.mute", "off"}, {"track.1.send_1", 0.0},
    {"track.1.send_2", 90.0}, {"effect.2.delay.volume", 90.0}, {"effect.3.filter.cutoff", 700.0},
    {"effect.4.eq.on", "on"}, {"effect.4.eq.band.3.gain", 12.0}};
const Settings changedBack{{"track.1.volume", 90.0}, {"track.1.mute", "on"}, {"track.1.send_1", 80.0},
    {"track.1.send_2", 10.0}, {"effect.2.delay.volume", 20.0}, {"effect.3.filter.cutoff", 9000.0},
    {"effect.4.eq.on", "off"}, {"effect.4.eq.band.3.gain", -9.0}};

/// A bass holds on track 2, and nothing changes in it. Otherwise all would be silent, and then nothing has to slide.
/// Short notes come on track 1. Each pattern has 16 steps.
Song songWithBass(int columns)
{
    Song song = emptySong();
    song.effects[0] = Delay{.left = EchoSteps{1}, .right = EchoSteps{1}, .repeats = Repeats{0}};
    song.effects[1] = song.effects[0];
    song.effects[2] = TrackFilter{};
    song.effects[3] = Eq{};
    song.tracks[0].sends[2] = song.tracks[0].sends[3] = Volume{100};
    song.patterns.clear();
    song.order.clear();
    for (int number = 0; number < columns; ++number) {
        Pattern& pattern = song.patterns.emplace_back(Pattern{.id = patternWithNumber(number)});
        pattern.at({1, 0}) = Note{.pitch = Pitch{38}, .instrument = InstrumentNumber{2}};
        pattern.at({3, 16}) = PatternBreak{};
        song.order.push_back(Column::with(pattern.id));
    }
    return song;
}

/// A short note on the step of the change. Its echo is over when everything goes back.
void changeWithNote(Song& song, int pattern, int step)
{
    Pattern& changing = song.patterns[static_cast<std::size_t>(pattern)];
    changing.at({0, step}) = Note{.pitch = Pitch{45}};
    changing.automation[{0, step}].changes = changed;
    changing.automation[{0, step + 5}].changes = changedBack;
}

using Act = std::function<void(SongPlayer&)>;

/// Plays, does something after so many frames, and plays on.
std::vector<float> playedWith(const Song& song, PlayOptions options, int before, const Act& act, int after)
{
    Recorder recorder(options);
    recorder.player->play({0, 0});
    recorder.record(*playable(song), before);
    act(*recorder.player);
    recorder.record(*playable(song), after);
    return recorder.sound;
}

} // namespace

TEST_CASE("a note on the step of a change has the new sound, however the song gets there")
{
    Song song = songWithBass(2);
    PlayOptions options;
    Act act = [](SongPlayer&) {};
    SUBCASE("step by step") { changeWithNote(song, 0, 8); }
    SUBCASE("with Shuffle")
    {
        song.shuffle = Shuffle{Shuffle::highest};
        changeWithNote(song, 0, 7);
    }
    SUBCASE("on the first step of the next column") { changeWithNote(song, 1, 0); }
    SUBCASE("when the song begins again") { changeWithNote(song, 0, 0); }
    SUBCASE("when a loop goes back")
    {
        options.loopPattern = true;
        changeWithNote(song, 0, 0);
    }
    SUBCASE("after a jump to a step")
    {
        act = [](SongPlayer& player) { player.jumpTo({1, 6}); };
        changeWithNote(song, 1, 6);
    }
    SUBCASE("after a jump to a column")
    {
        act = [](SongPlayer& player) { player.jumpToPlace(1); };
        changeWithNote(song, 1, 3);
    }
    SUBCASE("after a jump over the change")
    {
        act = [](SongPlayer& player) { player.jumpTo({1, 3}); };
        song.patterns[0].automation[{0, 8}].changes = changed;
        song.patterns[1].at({0, 3}) = Note{.pitch = Pitch{45}};
    }
    constexpr int before = 2 * framesInStep + 100;
    constexpr int after = 40 * framesInStep;
    const std::vector<float> sound = playedWith(song, options, before, act, after);
    CHECK(isSame(sound, playedWith(always(song, changed), options, before, act, after)));
    CHECK(sound != playedWith(always(song, changedBack), options, before, act, after));
}

TEST_CASE("when a song begins again, its first note has the settings of the song, though no automation note is there")
{
    Song song = songWithBass(2);
    song.patterns[0].at({0, 0}) = Note{.pitch = Pitch{45}};
    song.patterns[1].automation[{0, 8}].changes = changedBack;
    int before = 0;
    Act act = [](SongPlayer&) {};
    SUBCASE("by itself") {}
    SUBCASE("after a jump")
    {
        before = 26 * framesInStep + 100;
        act = [](SongPlayer& player) { player.jumpTo({0, 0}); };
    }
    constexpr int after = 40 * framesInStep;
    const std::vector<float> sound = playedWith(song, {}, before, act, after);
    CHECK(isSame(sound, playedWith(withoutAutomation(song), {}, before, act, after)));
}

TEST_CASE("after a jump into a slide, a note begins with what the slide has reached there")
{
    Song song = songWithBass(2);
    song.patterns[1].automation[{0, 0}].changes = {{"track.1.volume", 100.0}};
    song.patterns[1].automation[{0, 8}] = {.changes = {{"track.1.volume", 0.0}}, .glide = true};
    Song withNote = song;
    withNote.patterns[1].at({0, 6}) = Note{.pitch = Pitch{45}};
    /// Of the first 10 ms of the note alone, in dB.
    const auto levelWhen = [&](const PlayPosition& from, int before, const Act& act) {
        std::vector<float> sounds[2];
        for (const bool hasNote : {false, true}) {
            const auto same = playable(hasNote ? withNote : song);
            Recorder recorder;
            recorder.player->play(from);
            recorder.record(*same, before);
            act(*recorder.player);
            recorder.record(*same, 8 * framesInStep);
            sounds[hasNote ? 1 : 0] = recorder.sound;
        }
        auto [bass, both] = std::ranges::mismatch(sounds[0], sounds[1]);
        REQUIRE(sounds[0].end() - bass > 960);
        double sum = 0;
        for (int sample = 0; sample < 960; ++sample, ++bass, ++both)
            sum += (double{*both} - *bass) * (double{*both} - *bass);
        return 10 * std::log10(sum);
    };
    const double inOrder = levelWhen({1, 0}, 100, [](SongPlayer&) {});
    const double jumped = levelWhen({0, 0}, 2 * framesInStep + 100, [](SongPlayer& player) { player.jumpTo({1, 6}); });
    CHECK(std::abs(inOrder - jumped) < 0.3);
}
