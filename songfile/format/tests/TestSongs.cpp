#include "songfile/format/tests/TestSongs.h"

#include "songfile/format/FileKind.h"
#include "songfile/format/FileLimits.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <numeric>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace iconsequence::test {

namespace {

SettingRule number(std::string id, double lowest, double highest, double normal)
{
    return {.id = std::move(id), .lowest = lowest, .highest = highest, .startingValue = normal, .whenMissing = normal};
}

SettingRule whole(std::string id, double lowest, double highest, double normal)
{
    SettingRule rule = number(std::move(id), lowest, highest, normal);
    rule.whole = true;
    return rule;
}

SettingRule numberOrOff(std::string id, double lowest, double highest)
{
    return {.id = std::move(id), .lowest = lowest, .highest = highest, .canBeOff = true, .startingValue = "off",
            .whenMissing = "off"};
}

SettingRule choice(std::string id, std::vector<std::string> choices, const std::string& normal)
{
    return {.id = std::move(id), .choices = std::move(choices), .startingValue = normal, .whenMissing = normal};
}

SettingRule ofWholeSound(SettingRule rule)
{
    rule.ofWholeSound = true;
    return rule;
}

SettingRule leftOutUnlessChanged(SettingRule rule)
{
    rule.leftOutUnlessChanged = true;
    return rule;
}

SettingRule ofArpeggiator(SettingRule rule)
{
    rule.ofArpeggiator = true;
    return ofWholeSound(leftOutUnlessChanged(std::move(rule)));
}

SettingRule arpeggioSpeed()
{
    SettingRule rule = ofArpeggiator(choice("arpeggio_speed",
        {"1_per_step", "2_per_step", "3_per_step", "4_per_step", "6_per_step", "8_per_step", "all_at_once"},
        "1_per_step"));
    rule.whenMissing = "4_per_step"; // As new sounds had it in test 54.
    rule.laterChoices = {"1_per_16_steps", "1_per_8_steps", "1_per_6_steps", "1_per_4_steps", "1_per_3_steps",
        "3_per_8_steps", "1_per_2_steps", "2_per_3_steps", "3_per_4_steps", "5_per_4_steps", "4_per_3_steps",
        "3_per_2_steps", "5_per_2_steps", "5_per_step"};
    rule.choices.insert(rule.choices.end(), rule.laterChoices.begin(), rule.laterChoices.end());
    return rule;
}

SettingRule lfoSteps()
{
    SettingRule rule = choice("lfo_steps",
        {"32_steps", "16_steps", "12_steps", "8_steps", "6_steps", "4_steps", "3_steps", "2.67_steps", "2_steps",
            "1.33_steps", "1_steps", "0.5_steps", "0.33_steps", "0.25_steps"},
        "4_steps");
    rule.laterChoices = {"0.33_steps", "0.25_steps"};
    return rule;
}

SettingRule arpeggioPitch(std::string id, ControlValue normal)
{
    SettingRule rule = ofArpeggiator(numberOrOff(std::move(id), -24, 24));
    rule.whole = true;
    rule.startingValue = rule.whenMissing = std::move(normal);
    return rule;
}

class Dice {
public:
    explicit Dice(std::mt19937& source) : random(source) {}

    int from(int lowest, int highest) { return std::uniform_int_distribution(lowest, highest)(random); }
    double between(double lowest, double highest) { return std::uniform_real_distribution(lowest, highest)(random); }
    bool oneIn(int count) { return from(1, count) == 1; }

    template <typename List>
    const auto& pick(const List& list)
    {
        return list[static_cast<std::size_t>(from(0, static_cast<int>(std::size(list)) - 1))];
    }

private:
    std::mt19937& random;
};

std::string randomText(Dice& dice, int mostCharacters)
{
    static const std::vector<std::string> characters{
        "a", "Z", "0", " ", "\"", "\\", "/", "\n", "\r", "\t", "\x01", "\x1f", "\x7f", "é", "ß", "€", "音", "🎵", "{", "]"};
    std::string text;
    for (int count = dice.from(0, mostCharacters); count > 0; --count)
        text += dice.pick(characters);
    return text;
}

ControlValue randomValue(Dice& dice, const SettingRule& rule)
{
    if (!rule.choices.empty())
        return dice.oneIn(20) ? std::string("not_known_yet") : dice.pick(rule.choices);
    if (rule.canBeOff && dice.oneIn(3))
        return "off";
    if (rule.whole)
        return static_cast<double>(dice.from(static_cast<int>(rule.lowest), static_cast<int>(rule.highest)));
    return dice.between(rule.lowest, rule.highest);
}

DrawnWave randomWave(Dice& dice)
{
    DrawnWave wave{randomText(dice, DrawnWave::longestName), {}};
    wave.points.resize(static_cast<std::size_t>(dice.from(DrawnWave::fewestPoints, 40)));
    for (std::int16_t& point : wave.points)
        point = static_cast<std::int16_t>(dice.from(-DrawnWave::highest, DrawnWave::highest));
    return wave;
}

ControlValues randomSettings(Dice& dice, const SoundRules& rules)
{
    static const std::vector<ControlValue> unknown{UnknownValue{"[1,2.50,null,{\"a\":[]},\"x y\"]"}, UnknownValue{"1e999"},
                                                   UnknownValue{"true"}, 0.1, "text"};
    ControlValues settings;
    for (const SettingRule& rule : rules.settings)
        if (!dice.oneIn(10))
            settings[rule.id] = randomValue(dice, rule);
    if (dice.oneIn(10))
        settings["zz_later"] = dice.pick(unknown);
    if (dice.oneIn(5))
        settings[std::string(drawnWaveSetting)] = randomWave(dice);
    return settings;
}

Instrument randomInstrument(Dice& dice)
{
    static const SoundRules rulesOfOthers = rulesOfOscillator(synthRules());
    Instrument instrument;
    instrument.name = randomText(dice, longestInstrumentName);
    instrument.isDrum = dice.oneIn(4);
    instrument.synthVersion = SynthVersion(dice.oneIn(10) ? dice.from(2, SynthVersion::highest) : 1);
    instrument.controls = randomSettings(dice, synthRules());
    if (dice.oneIn(2))
        for (ControlValues& oscillator : instrument.otherOscillators)
            if (!dice.oneIn(3))
                oscillator = randomSettings(dice, rulesOfOthers);
    return instrument;
}

Note randomNote(Dice& dice)
{
    return {.pitch = Pitch(dice.from(Pitch::lowest, Pitch::highest)),
            .instrument = InstrumentNumber(dice.from(InstrumentNumber::lowest, InstrumentNumber::highest)),
            .velocity = Velocity(dice.from(Velocity::lowest, Velocity::highest)),
            .glide = dice.oneIn(5)};
}

/// Also with one pitch only, or with none.
ArpPitches randomArp(Dice& dice)
{
    ArpPitches arp;
    const int oneIn = dice.from(1, 4);
    for (std::size_t place = 0; place < ArpPitches::count; ++place)
        if (dice.oneIn(oneIn))
            arp.set(place, dice.from(-ArpPitches::furthest, ArpPitches::furthest));
    return arp;
}

Slot randomSlot(Dice& dice, int oneNoteIn)
{
    if (dice.oneIn(oneNoteIn)) {
        Note note = randomNote(dice);
        if (dice.oneIn(4))
            note.arp = randomArp(dice);
        return note;
    }
    if (dice.oneIn(40))
        return Stop{};
    if (dice.oneIn(200))
        return PatternBreak{};
    return Empty{};
}

std::optional<OwnColour> randomColour(Dice& dice)
{
    if (dice.oneIn(2))
        return std::nullopt;
    const auto part = [&] { return static_cast<std::uint8_t>(dice.from(0, 255)); };
    const auto red = part();
    const auto green = part();
    return OwnColour{red, green, part()};
}

Pattern randomPattern(Dice& dice, PatternId id)
{
    Pattern pattern{.id = id, .colour = randomColour(dice)};
    if (dice.oneIn(6))
        return pattern;
    const int oneNoteIn = dice.from(1, 20);
    for (auto& track : pattern.slots)
        for (Slot& slot : track)
            slot = randomSlot(dice, oneNoteIn);
    return pattern;
}

/// It holds at least one pattern. The same one can be in several rows.
Column randomColumn(Dice& dice, const std::vector<Pattern>& patterns)
{
    Column column = Column::with(dice.pick(patterns).id, dice.from(0, rowCount - 1));
    for (auto& slot : column.patterns)
        if (dice.oneIn(3))
            slot = dice.pick(patterns).id;
    return column;
}

Eq randomEq(Dice& dice)
{
    Eq eq{.isOn = dice.oneIn(2)};
    for (EqBand& band : eq.bands)
        band = {.type = static_cast<EqBand::Type>(dice.from(0, 6)),
            .frequency = EqFrequency(dice.from(EqFrequency::lowest, EqFrequency::highest)),
            .gain = EqGain(dice.from(EqGain::lowest, EqGain::highest)),
            .q = EqQ(dice.from(EqQ::lowest, EqQ::highest)),
            .slope = static_cast<EqBand::Slope>(dice.from(0, 3)),
            .shift = EqShift(dice.from(EqShift::lowest, EqShift::highest))};
    return eq;
}

void fillAtRandom(Dice& dice, std::span<Effect> effects)
{
    for (Effect& effect : effects) {
        if (dice.oneIn(2))
            effect = NoEffect{};
        else if (dice.oneIn(2))
            effect = Reverb{.length = ReverbLength(dice.from(ReverbLength::lowest, ReverbLength::highest)),
                .gapSync = dice.oneIn(2),
                .gap = ReverbGap(dice.from(ReverbGap::lowest, ReverbGap::highest)),
                .gapSteps = ReverbGapSteps(dice.from(ReverbGapSteps::lowest, ReverbGapSteps::highest)),
                .lowCut = LowCut(dice.from(LowCut::lowest, LowCut::highest)),
                .highCut = HighCut(dice.from(HighCut::lowest, HighCut::highest)),
                .volume = Volume(dice.from(0, 100)),
                .duck = DuckAmount(dice.oneIn(2) ? 0 : dice.from(0, 100)),
                .shimmer = ShimmerAmount(dice.oneIn(2) ? 0 : dice.from(0, 100)),
                .isOn = dice.oneIn(2)};
        else if (dice.oneIn(2))
            effect = TrackFilter{.type = static_cast<TrackFilter::Type>(dice.from(0, 2)),
                .cutoff = Cutoff(dice.from(Cutoff::lowest, Cutoff::highest)),
                .resonance = Resonance(dice.from(Resonance::lowest, Resonance::highest)),
                .gain = FilterGain(dice.from(FilterGain::lowest, FilterGain::highest)),
                .slope = static_cast<TrackFilter::Slope>(dice.from(0, 1)),
                .wobble = Wobble(dice.from(Wobble::lowest, Wobble::highest)),
                .shape = static_cast<TrackFilter::Shape>(dice.from(0, 3)),
                .sync = dice.oneIn(2),
                .steps = WobbleSteps::at(dice.from(0, WobbleSteps::count - 1)),
                .speed = WobbleSpeed(dice.from(WobbleSpeed::lowest, WobbleSpeed::highest)),
                .isOn = dice.oneIn(2)};
        else if (dice.oneIn(2))
            effect = Compressor{
                .threshold = CompressorThreshold(dice.from(CompressorThreshold::lowest, CompressorThreshold::highest)),
                .ratio = CompressorRatio(dice.from(CompressorRatio::lowest, CompressorRatio::highest)),
                .attack = CompressorAttack(dice.from(CompressorAttack::lowest, CompressorAttack::highest)),
                .release = CompressorRelease(dice.from(CompressorRelease::lowest, CompressorRelease::highest)),
                .gain = CompressorGain(dice.from(CompressorGain::lowest, CompressorGain::highest)),
                .mix = CompressorMix(dice.from(CompressorMix::lowest, CompressorMix::highest)),
                .sidechain = CompressorSidechain(dice.from(0, trackCount)),
                .bassCut = dice.oneIn(2)
                    ? std::optional(CompressorBassCut(dice.from(CompressorBassCut::lowest, CompressorBassCut::highest)))
                    : std::nullopt,
                .autoGain = dice.oneIn(2),
                .isOn = dice.oneIn(2)};
        else if (dice.oneIn(2))
            effect = randomEq(dice);
        else if (dice.oneIn(2))
            effect = TubeDrive{.drive = TubeDriveAmount(dice.from(TubeDriveAmount::lowest, TubeDriveAmount::highest)),
                .tone = TubeDriveTone(dice.from(TubeDriveTone::lowest, TubeDriveTone::highest)),
                .volume = TubeDriveVolume(dice.from(TubeDriveVolume::lowest, TubeDriveVolume::highest)),
                .isOn = dice.oneIn(2),
                .cleanBass = dice.oneIn(2)
                    ? std::optional(TubeDriveBass(dice.from(TubeDriveBass::lowest, TubeDriveBass::highest)))
                    : std::nullopt,
                .mode = static_cast<TubeDrive::Mode>(dice.from(0, TubeDrive::modeCount - 1))};
        else if (dice.oneIn(2))
            effect = Amp{.gain = AmpGain(dice.from(AmpGain::lowest, AmpGain::highest)),
                .bass = AmpBass(dice.from(AmpBass::lowest, AmpBass::highest)),
                .mid = AmpMid(dice.from(AmpMid::lowest, AmpMid::highest)),
                .treble = AmpTreble(dice.from(AmpTreble::lowest, AmpTreble::highest)),
                .volume = AmpVolume(dice.from(AmpVolume::lowest, AmpVolume::highest)),
                .sweetSpot = AmpSweetSpot(dice.from(AmpSweetSpot::lowest, AmpSweetSpot::highest)),
                .model = static_cast<Amp::Model>(dice.from(0, Amp::modelCount - 1)),
                .isOn = dice.oneIn(2),
                .box = static_cast<Amp::Box>(dice.from(0, Amp::boxCount - 1)),
                .mic = static_cast<Amp::Mic>(dice.from(0, Amp::micCount - 1))};
        else if (dice.oneIn(2))
            effect = Fuzz{.drive = FuzzDrive(dice.from(FuzzDrive::lowest, FuzzDrive::highest)),
                .fuzz = FuzzAmount(dice.from(FuzzAmount::lowest, FuzzAmount::highest)),
                .tone = FuzzTone(dice.from(FuzzTone::lowest, FuzzTone::highest)),
                .volume = FuzzVolume(dice.from(FuzzVolume::lowest, FuzzVolume::highest)),
                .isOn = dice.oneIn(2),
                .octave = FuzzOctave(dice.oneIn(2) ? 0 : dice.from(1, FuzzOctave::highest)),
                .starve = FuzzStarve(dice.oneIn(2) ? 0 : dice.from(1, FuzzStarve::highest))};
        else if (dice.oneIn(2))
            effect = Pumper{.sync = dice.oneIn(2),
                .steps = PumperSteps::at(dice.from(0, PumperSteps::count - 1)),
                .speed = PumperSpeed(dice.from(PumperSpeed::lowest, PumperSpeed::highest)),
                .depth = PumperDepth(dice.from(PumperDepth::lowest, PumperDepth::highest)),
                .attack = PumperAttack(dice.from(PumperAttack::lowest, PumperAttack::highest)),
                .hold = PumperHold(dice.from(PumperHold::lowest, PumperHold::highest)),
                .release = PumperRelease(dice.from(PumperRelease::lowest, PumperRelease::highest)),
                .shape = PumperShape(dice.from(PumperShape::lowest, PumperShape::highest)),
                .shift = PumperShift(dice.from(PumperShift::lowest, PumperShift::highest)),
                .sidechain = Sidechain(dice.from(0, trackCount)),
                .bassOnly = dice.oneIn(2) ? std::optional(PumperBass(dice.from(60, 500))) : std::nullopt,
                .isOn = dice.oneIn(2)};
        else if (dice.oneIn(2))
            effect = Gate{.threshold = GateThreshold(dice.from(GateThreshold::lowest, GateThreshold::highest)),
                .attack = GateAttack(dice.from(GateAttack::lowest, GateAttack::highest)),
                .hold = GateHold(dice.from(GateHold::lowest, GateHold::highest)),
                .release = GateRelease(dice.from(GateRelease::lowest, GateRelease::highest)),
                .range = GateRange(dice.from(GateRange::lowest, GateRange::highest)),
                .sidechain = Sidechain(dice.from(0, trackCount)),
                .isOn = dice.oneIn(2)};
        else if (dice.oneIn(2))
            effect = Tremolo{.sync = dice.oneIn(2),
                .steps = TremoloSteps::at(dice.from(0, TremoloSteps::count - 1)),
                .speed = TremoloSpeed(dice.from(TremoloSpeed::lowest, TremoloSpeed::highest)),
                .depth = TremoloDepth(dice.from(TremoloDepth::lowest, TremoloDepth::highest)),
                .shape = TremoloShape(dice.from(TremoloShape::lowest, TremoloShape::highest)),
                .stereo = TremoloStereo(dice.from(TremoloStereo::lowest, TremoloStereo::highest)),
                .isOn = dice.oneIn(2)};
        else if (dice.oneIn(2))
            effect = Crusher{.bits = CrusherBits(dice.from(CrusherBits::lowest, CrusherBits::highest)),
                .rate = CrusherRate(dice.from(CrusherRate::lowest, CrusherRate::highest)),
                .jitter = CrusherJitter(dice.from(CrusherJitter::lowest, CrusherJitter::highest)),
                .tone = CrusherTone(dice.from(CrusherTone::lowest, CrusherTone::highest)),
                .cleanBass = dice.oneIn(2) ? std::optional(CrusherBass(dice.from(60, 500))) : std::nullopt,
                .volume = CrusherVolume(dice.from(CrusherVolume::lowest, CrusherVolume::highest)),
                .isOn = dice.oneIn(2)};
        else if (dice.oneIn(2))
            effect = Distortion{.gain = DistortionGain(dice.from(DistortionGain::lowest, DistortionGain::highest)),
                .bass = DistortionBass(dice.from(DistortionBass::lowest, DistortionBass::highest)),
                .treble = DistortionTreble(dice.from(DistortionTreble::lowest, DistortionTreble::highest)),
                .scoop = DistortionScoop(dice.from(DistortionScoop::lowest, DistortionScoop::highest)),
                .sweetSpot = DistortionSweetSpot(dice.from(DistortionSweetSpot::lowest, DistortionSweetSpot::highest)),
                .volume = DistortionVolume(dice.from(DistortionVolume::lowest, DistortionVolume::highest)),
                .magic = DistortionMagic(dice.from(DistortionMagic::lowest, DistortionMagic::highest)),
                .ball = dice.oneIn(2) ? Distortion::Ball::shoot : Distortion::Ball::roll,
                .sync = dice.oneIn(2),
                .steps = DistortionSteps::at(dice.from(0, DistortionSteps::count - 1)),
                .speed = DistortionSpeed(dice.from(DistortionSpeed::lowest, DistortionSpeed::highest)),
                .isOn = dice.oneIn(2)};
        else if (dice.oneIn(2))
            effect = Flanger{.sync = dice.oneIn(2),
                .steps = FlangerSteps::at(dice.from(0, FlangerSteps::count - 1)),
                .speed = FlangerSpeed(dice.from(FlangerSpeed::lowest, FlangerSpeed::highest)),
                .depth = FlangerDepth(dice.from(FlangerDepth::lowest, FlangerDepth::highest)),
                .delay = FlangerDelay(dice.from(FlangerDelay::lowest, FlangerDelay::highest)),
                .feedback = FlangerFeedback(dice.from(FlangerFeedback::lowest, FlangerFeedback::highest)),
                .stereo = FlangerStereo(dice.from(FlangerStereo::lowest, FlangerStereo::highest)),
                .mix = FlangerMix(dice.from(FlangerMix::lowest, FlangerMix::highest)),
                .throughZero = dice.oneIn(2),
                .isOn = dice.oneIn(2)};
        else if (dice.oneIn(2))
            effect = RingMod{.frequency = RingModFrequency(dice.from(RingModFrequency::lowest, RingModFrequency::highest)),
                .transpose = RingModTranspose(dice.from(RingModTranspose::lowest, RingModTranspose::highest)),
                .wave = RingModWave(dice.from(RingModWave::lowest, RingModWave::highest)),
                .direction = static_cast<RingMod::Direction>(dice.from(0, 2)),
                .wobble = RingModWobble(dice.from(RingModWobble::lowest, RingModWobble::highest)),
                .sync = dice.oneIn(2),
                .steps = RingModSteps::at(dice.from(0, RingModSteps::count - 1)),
                .speed = RingModSpeed(dice.from(RingModSpeed::lowest, RingModSpeed::highest)),
                .followNotes = dice.oneIn(2),
                .mix = RingModMix(dice.from(RingModMix::lowest, RingModMix::highest)),
                .isOn = dice.oneIn(2)};
        else if (dice.oneIn(2))
            effect = Chorus{.sync = dice.oneIn(2),
                .steps = ChorusSteps::at(dice.from(0, ChorusSteps::count - 1)),
                .speed = ChorusSpeed(dice.from(ChorusSpeed::lowest, ChorusSpeed::highest)),
                .depth = ChorusDepth(dice.from(ChorusDepth::lowest, ChorusDepth::highest)),
                .voices = ChorusVoices(dice.from(ChorusVoices::lowest, ChorusVoices::highest)),
                .stereo = ChorusStereo(dice.from(ChorusStereo::lowest, ChorusStereo::highest)),
                .cleanBass = dice.oneIn(2)
                    ? std::optional(ChorusBass(dice.from(ChorusBass::lowest, ChorusBass::highest)))
                    : std::nullopt,
                .warm = dice.oneIn(2),
                .mix = ChorusMix(dice.from(ChorusMix::lowest, ChorusMix::highest)),
                .isOn = dice.oneIn(2)};
        else
            effect = Delay{.left = EchoSteps::at(dice.from(0, EchoSteps::count - 1)),
                .right = EchoSteps::at(dice.from(0, EchoSteps::count - 1)),
                .repeats = Repeats(dice.from(Repeats::lowest, Repeats::highest)),
                .highCut = HighCut(dice.from(HighCut::lowest, HighCut::highest)),
                .volume = Volume(dice.from(0, 100)),
                .duck = DuckAmount(dice.oneIn(2) ? 0 : dice.from(0, 100)),
                .pingPong = dice.oneIn(2),
                .tape = TapeAmount(dice.oneIn(2) ? 0 : dice.from(0, 100)),
                .isOn = dice.oneIn(2)};
    }
}

void addRandomEffects(Dice& dice, Song& song)
{
    fillAtRandom(dice, song.effects);
    if (dice.oneIn(2))
        fillAtRandom(dice, song.masterEffects);
    for (TrackGroupSettings& group : song.trackGroups)
        if (dice.oneIn(8))
            fillAtRandom(dice, group.effects);
    if (dice.oneIn(3))
        song.masterEffects[2] = Maximizer{
            .loudness = MaximizerLoudness(dice.from(MaximizerLoudness::lowest, MaximizerLoudness::highest)),
            .ceiling = MaximizerCeiling(dice.from(MaximizerCeiling::lowest, MaximizerCeiling::highest)),
            .release = MaximizerRelease(dice.from(MaximizerRelease::lowest, MaximizerRelease::highest)),
            .isOn = dice.oneIn(2)};
    for (TrackSettings& track : song.tracks)
        if (dice.oneIn(3))
            for (Volume& amount : track.sends)
                amount = Volume(dice.from(0, 100));
    for (std::size_t place = 0; place < song.effects.size(); ++place)
        song.effectsTurnedAround[place] =
            !std::holds_alternative<NoEffect>(song.effects[place]) && dice.oneIn(2);
    for (int place = 0; place < effectPlaceCount; ++place) {
        const int number = dice.from(0, effectPlaceCount + rowCount - 1);
        const EffectGoal goal =
            number < effectPlaceCount ? EffectGoal{ToEffect{number}} : ToGroup{number - effectPlaceCount};
        if (canGoTo(song, place, goal))
            song.effectGoals[static_cast<std::size_t>(place)] = goal;
    }
}

std::string testFile(const std::string& name)
{
    std::ifstream file(SONGFILE_FORMAT_TESTS "/" + name, std::ios::binary);
    REQUIRE(file.is_open());
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

} // namespace

const SoundRules& synthRules()
{
    static const SoundRules rules{
        .settings = {
            choice("waveform",
                   {"sine", "triangle", "stair_triangle", "saw", "stair_saw", "pulse", "bump", "organ",
                    "chime", "voice", "tear", "metal", "crunch", "hiss", "clap", "drawn"},
                   "pulse"),
            number("width", 5, 50, 50),
            whole("tune", -36, 36, 0),
            number("sub_level", 0, 100, 0),
            whole("sub_octave", 1, 2, 1),
            choice("filter_type", {"low", "band", "high"}, "low"),
            number("cutoff", 20, 18'000, 18'000),
            number("resonance", 0, 100, 0),
            number("attack", 1, 5'000, 1),
            number("decay", 10, 10'000, 300),
            number("sustain", 0, 100, 100),
            number("release", 10, 10'000, 50),
            choice("length_sync", {"off", "on"}, "off"),
            numberOrOff("length_ms", 10, 10'000),
            choice("length_steps",
                   {"0.1_steps", "0.2_steps", "0.3_steps", "0.4_steps", "0.5_steps", "0.6_steps", "0.7_steps",
                    "0.8_steps", "0.9_steps", "1_steps", "1.1_steps", "1.2_steps", "1.3_steps", "1.4_steps",
                    "1.5_steps", "1.6_steps", "1.7_steps", "1.8_steps", "1.9_steps", "2_steps", "3_steps",
                    "4_steps", "6_steps", "8_steps", "12_steps", "16_steps", "32_steps", "off"},
                   "off"),
            choice("lfo_shape", {"sine", "ramp", "square", "random"}, "sine"),
            number("lfo_hz", 0.05, 20, 5),
            lfoSteps(),
            choice("lfo_sync", {"off", "on"}, "off"),
            choice("lfo_target", {"pitch", "cutoff", "volume", "pan"}, "pitch"),
            number("lfo_amount", -100, 100, 0),
            number("volume", 0, 2, 1),
            number("pan", -100, 100, 0),
            ofWholeSound(number("glide_time", 0.25, 16, 1)),
            ofWholeSound(leftOutUnlessChanged(number("sound_volume", 0, 2, 1))),
            ofArpeggiator(choice("arpeggio", {"off", "on"}, "off")),
            arpeggioPitch("arpeggio_1", 0.0),
            arpeggioPitch("arpeggio_2", "off"),
            arpeggioPitch("arpeggio_3", "off"),
            arpeggioPitch("arpeggio_4", "off"),
            arpeggioPitch("arpeggio_5", "off"),
            arpeggioSpeed(),
            number("sweep_to_pitch", -48, 48, 0),
            number("sweep_to_cutoff", -8, 8, 0),
            number("sweep_time", 10, 10'000, 200),
            ofWholeSound(choice(
                "chord",
                {"off", "fifth", "major", "minor", "sus_2", "sus_4", "diminished", "seventh", "major_7", "minor_7"},
                "off")),
            ofWholeSound(choice(
                "roll", {"off", "1_per_step", "2_per_step", "3_per_step", "4_per_step", "6_per_step", "8_per_step"},
                "off")),
        },
        .wavesWithWidth = {"sine", "triangle", "stair_triangle", "saw", "stair_saw", "pulse", "bump", "organ", "chime",
            "voice", "tear", "metal", "crunch", "drawn"},
        .wavesWithoutWidth = {"hiss", "clap"}};
    return rules;
}

SoundRules rulesOfTest54()
{
    SoundRules before = synthRules();
    SettingRule& speed = *std::ranges::find(before.settings, std::string("arpeggio_speed"), &SettingRule::id);
    speed.startingValue = speed.whenMissing;
    std::erase_if(speed.choices, [&](const std::string& choice) { return isLaterChoice(speed, choice); });
    speed.laterChoices.clear();
    return before;
}

SoundRules rulesBeforeArpeggiator()
{
    SoundRules before = synthRules();
    std::erase_if(before.settings, [](const SettingRule& rule) { return rule.ofArpeggiator; });
    return before;
}

SoundRules rulesBeforeDrawnWaves()
{
    SoundRules before = rulesBeforeArpeggiator();
    std::erase(before.wavesWithWidth, "drawn");
    std::erase(std::ranges::find(before.settings, std::string("waveform"), &SettingRule::id)->choices, "drawn");
    return before;
}

SoundRules rulesBeforeWaveWidth()
{
    SoundRules before = rulesBeforeDrawnWaves();
    before.wavesWithWidth = {"pulse"};
    before.wavesWithoutWidth.clear();
    return before;
}

SoundRules rulesBeforeWidth()
{
    SoundRules before = synthRules();
    before.wavesWithWidth.clear();
    before.wavesWithoutWidth.clear();
    std::erase_if(before.settings, [](const SettingRule& rule) { return rule.id == "width"; });
    SettingRule& waves = *std::ranges::find(before.settings, std::string("waveform"), &SettingRule::id);
    waves.choices = {"sine", "triangle", "stair_triangle", "saw", "stair_saw", "square", "pulse_25", "pulse_12",
        "pulse_6", "bump", "organ", "chime", "voice", "tear", "metal", "crunch", "hiss", "clap"};
    waves.startingValue = waves.whenMissing = "square";
    REQUIRE(findProblem(before) == std::nullopt);
    return before;
}

std::string versionOneFile(std::string_view name)
{
    return testFile("version1/" + std::string(name));
}

std::string sampleSong()
{
    return testFile("version2/Sample.rib");
}

std::string fileWithWidth(std::string_view name)
{
    return testFile("version3/" + std::string(name));
}

std::string fileWithWaveWidth(std::string_view name)
{
    return testFile("version4/" + std::string(name));
}

std::string songWithTrackLock()
{
    return testFile("version5/Sample.rib");
}

std::string songWithAutomation()
{
    return testFile("version6/Sample.rib");
}

std::string songWithEffects()
{
    return testFile("version9/Sample.rib");
}

namespace {

/// The delay that is off in FX 8 makes way for another effect.
std::string songWithEffect(int version, const std::string& kindAndSettings)
{
    const auto numbered = [](int number) { return "\"formatVersion\": " + std::to_string(number); };
    return with(with(songWithEffects(), numbered(effectsVersion), numbered(version)), R"("kind": "delay",
      "on": false,
      "settings": {
        "left": 6,
        "right": 4,
        "repeats": 45,
        "high_cut": 12345,
        "volume": 61
      })",
        kindAndSettings);
}

} // namespace

std::string songWithReverb()
{
    return songWithEffect(reverbVersion, R"("kind": "reverb",
      "on": false,
      "settings": {
        "length_ms": 3210,
        "gap_sync": true,
        "gap_ms": 123,
        "gap_steps": 0.7,
        "low_cut": 345,
        "high_cut": 6789,
        "volume": 61
      })");
}

std::string songWithFilter()
{
    return songWithEffect(filterVersion, R"("kind": "filter",
      "on": false,
      "settings": {
        "type": "band",
        "cutoff": 2345,
        "resonance": 67
      })");
}

std::string songWithCompressor()
{
    return songWithEffect(compressorVersion, R"("kind": "compressor",
      "on": false,
      "settings": {
        "threshold": -23,
        "ratio": 3.5,
        "attack_ms": 45,
        "release_ms": 678,
        "gain": 7.5
      })");
}

std::string songWithTubeDrive()
{
    return songWithEffect(tubeDriveVersion, R"("kind": "tube_drive",
      "on": false,
      "settings": {
        "drive": 78,
        "tone": 34,
        "volume": -4.5
      })");
}

std::string songWithAmp()
{
    return songWithEffect(ampVersion, R"("kind": "amp",
      "on": false,
      "settings": {
        "gain": 78,
        "bass": 34,
        "mid": 12,
        "treble": 91,
        "volume": 3.5
      })");
}

std::string songWithFuzz()
{
    return songWithEffect(fuzzVersion, R"("kind": "fuzz",
      "on": false,
      "settings": {
        "drive": 82,
        "fuzz": 45,
        "tone": 37,
        "volume": 3.5
      })");
}

std::string songWithMasterEffects()
{
    const auto numbered = [](int number) { return "\"formatVersion\": " + std::to_string(number); };
    return with(with(songWithEffects(), numbered(effectsVersion), numbered(masterEffectsVersion)), R"("volume": 90
  })",
        R"("volume": 90,
    "effects": [
      {
        "place": 2,
        "kind": "filter",
        "settings": {
          "type": "high",
          "cutoff": 45,
          "resonance": 12
        }
      },
      {
        "place": 4,
        "kind": "delay",
        "on": false,
        "settings": {
          "left": 3,
          "right": 5,
          "repeats": 25,
          "high_cut": 4321,
          "volume": 19
        }
      }
    ]
  })");
}

std::string songWithMaximizer()
{
    return with(songWithMasterEffects(), R"("place": 2,
        "kind": "filter",
        "settings": {
          "type": "high",
          "cutoff": 45,
          "resonance": 12
        })",
        R"("place": 1,
        "kind": "maximizer",
        "on": false,
        "settings": {
          "loudness": 9.5,
          "ceiling": -3.0,
          "release_ms": 234
        })");
}

std::string songWithPumper()
{
    return songWithEffect(pumperVersion, R"("kind": "pumper",
      "on": false,
      "settings": {
        "sync": false,
        "speed_steps": 12,
        "speed_hz": 3.7,
        "depth": 85,
        "attack": 7,
        "hold": 13,
        "release": 45,
        "shape": 23,
        "shift": -9
      })");
}

std::string songWithGate()
{
    return songWithEffect(gateVersion, R"("kind": "gate",
      "on": false,
      "settings": {
        "threshold": -23,
        "attack_ms": 45,
        "hold_ms": 123,
        "release_ms": 678
      })");
}

std::string songWithTremolo()
{
    return songWithEffect(tremoloVersion, R"("kind": "tremolo",
      "on": false,
      "settings": {
        "sync": false,
        "speed_steps": 3,
        "speed_hz": 4.7,
        "depth": 85,
        "shape": 23,
        "stereo": 45
      })");
}

std::string songWithCrusher()
{
    return songWithEffect(crusherVersion, R"("kind": "crusher",
      "on": false,
      "settings": {
        "bits": 6,
        "rate_hz": 11000,
        "jitter": 25,
        "tone": 35,
        "clean_bass": 150,
        "volume": -4.5
      })");
}

std::string songWithVinyl()
{
    return songWithEffect(33, R"("kind": "vinyl",
      "on": false,
      "settings": {
        "year": 1920,
        "wear": 72,
        "crackle": 35,
        "warp": 8,
        "noise": 11,
        "mix": 65,
        "stop": true
      })");
}

std::string songWithDistortion()
{
    return songWithEffect(distortionVersion, R"("kind": "distortion",
      "on": false,
      "settings": {
        "gain": 75,
        "bass": 60,
        "treble": 40,
        "scoop": -35,
        "sweet_spot": 1200,
        "volume": -4.5,
        "magic": 70,
        "ball": "shoot",
        "sync": false,
        "speed_steps": 4,
        "speed_hz": 2.5
      })");
}

std::string songWithFlanger()
{
    return songWithEffect(flangerVersion, R"("kind": "flanger",
      "on": false,
      "settings": {
        "sync": true,
        "speed_steps": 32,
        "speed_hz": 1.25,
        "depth": 75,
        "delay_ms": 2.5,
        "feedback": -65,
        "stereo": 80,
        "mix": 55,
        "through_zero": true
      })");
}

std::string songWithRingMod()
{
    return songWithEffect(ringModVersion, R"("kind": "ring_mod",
      "on": false,
      "settings": {
        "frequency_hz": 640,
        "transpose": 7,
        "wave": 67,
        "direction": "up",
        "wobble": 45,
        "sync": true,
        "speed_steps": 32,
        "speed_hz": 1.25,
        "follow_notes": true,
        "mix": 70
      })");
}

std::string songWithChorus()
{
    return songWithEffect(chorusVersion, R"("kind": "chorus",
      "on": false,
      "settings": {
        "sync": true,
        "speed_steps": 32,
        "speed_hz": 1.25,
        "depth": 65,
        "voices": 6,
        "stereo": 90,
        "clean_bass": 150,
        "warm": true,
        "mix": 75
      })");
}

std::string songWithEq()
{
    return songWithEffect(eqVersion, R"("kind": "eq",
      "on": false,
      "settings": {
        "bands": [
          {
            "type": "pass",
            "frequency": 20,
            "gain": 0.0,
            "q": 0.3
          },
          {
            "type": "bell",
            "frequency": 345,
            "gain": -7.5,
            "q": 1.3
          },
          {
            "type": "bell",
            "frequency": 1000,
            "gain": 0.5,
            "q": 1.0
          },
          {
            "type": "bell",
            "frequency": 6789,
            "gain": 18.0,
            "q": 10.0
          },
          {
            "type": "shelf",
            "frequency": 20000,
            "gain": -18.0,
            "q": 0.7
          }
        ]
      })");
}

std::string fileWithOscillators(std::string_view name)
{
    return testFile("version7/" + std::string(name));
}

std::string fileWithDrawnWaves(std::string_view name)
{
    return testFile("version8/" + std::string(name));
}

std::string fileWithArpeggiator(std::string_view name)
{
    return testFile("arpeggiator/" + std::string(name));
}

std::string laterFile(std::string_view name)
{
    return testFile("later/" + std::string(name));
}

std::string songWithSavedSound()
{
    // From the bracket that opens the sound to the one that closes it, two spaces further to the right.
    const std::string file = versionOneFile("Sample.bit");
    const std::string field = "\"sound\": ";
    const std::size_t start = file.find(field) + field.size();
    std::string sound = file.substr(start, file.find("\n  }") + 4 - start);
    for (std::size_t line = sound.find('\n'); line != std::string::npos; line = sound.find('\n', line + 1))
        sound.insert(line + 1, "  ");
    const std::string patterns = "  \"patterns\": [";
    return with(sampleSong(), patterns,
                "  \"savedSounds\": [\n    " + sound + "\n  ],\n" + patterns);
}

std::string songWithTrackGroups()
{
    const std::string number = "\"formatVersion\": ";
    return with(with(sampleSong(), number + "2", number + std::to_string(trackGroupsVersion)), "  \"master\": {",
        R"(  "trackGroups": [
    {
      "volume": 100,
      "mute": false,
      "solo": false
    },
    {
      "volume": 37,
      "mute": true,
      "solo": false
    },
    {
      "volume": 0,
      "mute": false,
      "solo": true
    },
    {
      "volume": 99,
      "mute": true,
      "solo": true
    }
  ],
  "master": {)");
}

std::string withoutAppVersion(const std::string& text)
{
    const std::size_t start = text.find("  \"savedBy\"");
    REQUIRE(start != std::string::npos);
    return text.substr(0, start) + text.substr(text.find('\n', start) + 1);
}

std::string with(std::string text, std::string_view old, std::string_view replacement)
{
    const std::size_t position = text.find(old);
    REQUIRE_MESSAGE(position != std::string::npos, std::string(old));
    REQUIRE_MESSAGE(text.find(old, position + 1) == std::string::npos, std::string(old));
    return text.replace(position, old.size(), replacement);
}

Song songWithoutMasterEffects()
{
    Song song = makeNewSong();
    song.masterEffects = {};
    return song;
}

Song randomSong(std::mt19937& random)
{
    Dice dice(random);
    Song song;
    song.name = randomText(dice, longestSongName);
    song.author = randomText(dice, longestAuthor);
    song.comment = randomText(dice, longestComment);
    song.tempo = Tempo(dice.from(Tempo::lowest, Tempo::highest));
    song.shuffle = Shuffle(dice.from(Shuffle::lowest, Shuffle::highest));
    song.masterVolume = Volume(dice.from(Volume::lowest, Volume::highest));
    for (TrackSettings& track : song.tracks)
        track = {.volume = Volume(dice.from(0, 100)), .mute = dice.oneIn(20), .solo = dice.oneIn(20)};
    for (int count = dice.from(1, dice.oneIn(20) ? 99 : 8); count > 0; --count)
        song.instruments.push_back(randomInstrument(dice));
    for (Instrument& instrument : song.instruments)
        instrument.colour = randomColour(dice);

    std::vector<int> numbers(mostPatterns);
    std::iota(numbers.begin(), numbers.end(), 0);
    std::ranges::shuffle(numbers, random);
    numbers.resize(static_cast<std::size_t>(dice.from(1, dice.oneIn(20) ? mostPatterns : 12)));
    std::ranges::sort(numbers);
    for (const int number : numbers)
        song.patterns.push_back(randomPattern(dice, patternWithNumber(number)));
    for (int count = dice.from(1, dice.oneIn(20) ? mostOrderEntries : 30); count > 0; --count)
        song.order.push_back(randomColumn(dice, song.patterns));
    for (int count = dice.from(0, 3); count > 0; --count) {
        song.savedSounds.push_back(randomInstrument(dice));
        song.savedSounds.back().name = std::to_string(count) + randomText(dice, longestInstrumentName - 1);
    }
    if (dice.oneIn(2))
        addRandomEffects(dice, song);
    if (dice.oneIn(2))
        for (TrackGroupSettings& group : song.trackGroups) {
            group.volume = Volume(dice.from(0, 100));
            group.mute = dice.oneIn(4);
            group.solo = dice.oneIn(4);
        }
    return song;
}

namespace {

/// As many automation notes and changes as a song can have, and almost as many bytes that the app does not know.
void fillWithAutomation(Song& song, bool withUnknownControls)
{
    static_assert(mostAutomationChanges == mostAutomationNotes * 5 / 2); // So two and three by turns.
    const std::string later(mostUnknownAutomationBytes / mostAutomationChanges - 40, 'x');
    for (int count = 0; count < mostAutomationNotes; ++count) {
        const int slot = count % (tracksInPattern * stepCount);
        Pattern& pattern = song.patterns.at(static_cast<std::size_t>(count / (tracksInPattern * stepCount)));
        ControlChanges& changes = pattern.automation[{slot / stepCount, slot % stepCount}].changes;
        for (int change = 0; change < 2 + count % 2; ++change)
            if (withUnknownControls)
                changes[later + std::to_string(change)] = UnknownValue{"1"};
            else
                changes["instrument." + std::to_string(change + 1) + ".cutoff"] = 1000.0 / 3.0;
    }
}

} // namespace

Song largestSong(bool withUnknownSettings)
{
    std::mt19937 random(1);
    Dice dice(random);
    Song song;
    song.name = std::string(longestSongName, '\x01');
    song.author = std::string(longestAuthor, '\x01');
    song.comment = std::string(longestComment, '\x01');
    Instrument sound{.name = std::string(longestInstrumentName, '\x01'), .controls = {}};
    if (withUnknownSettings)
        sound.controls["x"] = unknownSettingOf(mostUnknownBytes);
    for (int number = 1; number <= InstrumentNumber::highest; ++number) {
        song.instruments.push_back(sound);
        song.instruments.back().sound = Identity();
    }
    for (int number = 100; number < 100 + mostSavedSounds; ++number) {
        song.savedSounds.push_back(sound);
        song.savedSounds.back().name.replace(0, 3, std::to_string(number));
    }
    for (int count = 0; count < mostPatterns; ++count) {
        Pattern pattern{.id = patternWithNumber(count)};
        for (auto& track : pattern.slots)
            for (Slot& slot : track) {
                Note note = randomNote(dice);
                note.arp = randomArp(dice);
                slot = note;
            }
        song.patterns.push_back(pattern);
    }
    for (std::size_t slot = 0; slot < mostOrderEntries * rowCount; ++slot) {
        if (slot % rowCount == 0)
            song.order.emplace_back();
        song.order.back().at(static_cast<int>(slot % rowCount)) = song.patterns[slot % song.patterns.size()].id;
    }
    fillWithAutomation(song, withUnknownSettings);
    return song;
}

UnknownValue unknownSettingOf(std::size_t bytes)
{
    // A comma, a line break, 8 spaces, "x", a colon, a space and two quotes come on top of the text.
    constexpr std::size_t around = 1 + 1 + 8 + 3 + 2 + 2;
    return {'"' + std::string(bytes - around, 'a') + '"'};
}

std::string nestedLists(int levels)
{
    return std::string(static_cast<std::size_t>(levels), '[') + std::string(static_cast<std::size_t>(levels), ']');
}

} // namespace iconsequence::test
