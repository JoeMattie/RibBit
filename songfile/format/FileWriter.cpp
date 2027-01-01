#include "songfile/format/FileWriter.h"

#include "songfile/format/AmpNames.h"
#include "songfile/format/ArpeggiatorUse.h"
#include "songfile/format/AutomationRules.h"
#include "songfile/format/BandNames.h"
#include "songfile/format/ColourText.h"
#include "songfile/format/DrawnWaveText.h"
#include "songfile/format/FileKind.h"
#include "songfile/format/FileLimits.h"
#include "songfile/format/FilterNames.h"
#include "songfile/format/GoalNames.h"
#include "songfile/format/JsonWriter.h"
#include "songfile/format/OriginNames.h"
#include "songfile/format/TubeDriveNames.h"
#include "songfile/format/WaveNames.h"

#include <algorithm>
#include <cmath>
#include <span>
#include <utility>
#include <variant>
#include <vector>

namespace iconsequence {

namespace {

bool usesEffects(const Song& song)
{
    return song.effects != usualEffects() || song.effectGoals != EffectGoals{}
        || song.effectsTurnedAround != EffectSwitches{}
        || std::ranges::any_of(song.tracks, [](const TrackSettings& track) { return track.sends != noSends; });
}

bool hasMasterEffect(const Song& song)
{
    return song.masterEffects != MasterPlaces{};
}

bool isAnyEffect(const Effect& effect)
{
    return !std::holds_alternative<NoEffect>(effect);
}

bool usesTrackGroups(const Song& song)
{
    return song.trackGroups != Song{}.trackGroups;
}

bool hasLaterBand(const Eq& eq)
{
    for (std::size_t band = 0; band < eq.bands.size(); ++band)
        if (isLaterType(eq.bands[band].type, band) || eq.bands[band].slope != EqBand{}.slope
            || eq.bands[band].shift != EqBand{}.shift)
            return true;
    return false;
}

bool hasNonStereoBand(const Eq& eq)
{
    return std::ranges::any_of(eq.bands, [](const EqBand& band) { return band.part != EqBand{}.part; });
}

bool hasBandThreshold(const Eq& eq)
{
    return std::ranges::any_of(eq.bands, [](const EqBand& band) { return band.threshold.has_value(); });
}

std::string_view nameOfPart(EqBand::Part part)
{
    switch (part) {
    case EqBand::Part::stereo:
        return "stereo";
    case EqBand::Part::middle:
        return "middle";
    case EqBand::Part::sides:
        return "sides";
    }
    return "stereo";
}

/// Also when only something that belongs to it is not as in a new filter.
bool hasWobble(const TrackFilter& filter)
{
    constexpr TrackFilter usual;
    return filter.wobble != usual.wobble || filter.shape != usual.shape || filter.sync != usual.sync
        || filter.steps != usual.steps || filter.speed != usual.speed;
}

int versionFor(const Reverb& reverb)
{
    int version = reverbVersion;
    if (reverb.duck != Reverb{}.duck)
        version = std::max(version, duckVersion);
    if (reverb.shimmer != Reverb{}.shimmer)
        version = std::max(version, shimmerVersion);
    return version;
}

/// What the file says about each of FX 1 to 8. Empty for one that stands there as usual.
using GoalsInFile = std::array<std::string, effectPlaceCount>;

GoalsInFile goalsInFile(const Song& song)
{
    GoalsInFile goals;
    for (std::size_t place = 0; place < goals.size(); ++place)
        if (song.effectsTurnedAround[place] || song.effectGoals[place] != EffectGoal{})
            goals[place] =
                isOnSend(song, static_cast<int>(place)) ? nameOf(song.effectGoals[place]) : std::string(insertName);
    return goals;
}

/// Whether any effect goes somewhere where only effectWaysVersion can bring it.
bool usesEffectWays(const Song& song)
{
    return song.effectsTurnedAround != EffectSwitches{}
        || std::ranges::any_of(
            song.effectGoals, [](const EffectGoal& goal) { return std::holds_alternative<ToGroup>(goal); });
}

int versionOfKind(const Effect& effect)
{
    if (const auto* delay = std::get_if<Delay>(&effect)) {
        const int ofDuck = delay->duck == Delay{}.duck ? effectsVersion : duckVersion;
        const int ofPingPong = delay->pingPong ? pingPongVersion : effectsVersion;
        const int ofTape = delay->tape == Delay{}.tape ? effectsVersion : tapeVersion;
        const int ofTimes = delay->left.isWhole() && delay->right.isWhole() ? effectsVersion : partsOfStepVersion;
        return std::max({ofDuck, ofPingPong, ofTape, ofTimes});
    }
    if (const auto* reverb = std::get_if<Reverb>(&effect))
        return versionFor(*reverb);
    if (const auto* filter = std::get_if<TrackFilter>(&effect)) {
        if (filter->follow != TrackFilter{}.follow || filter->sidechain != TrackFilter{}.sidechain)
            return filterFollowVersion;
        if (hasWobble(*filter))
            return filterWobbleVersion;
        if (filter->slope != TrackFilter{}.slope)
            return filterSlopeVersion;
        return filter->gain == TrackFilter{}.gain ? filterVersion : filterGainVersion;
    }
    if (const auto* compressor = std::get_if<Compressor>(&effect)) {
        const int ofSidechain =
            compressor->mix == Compressor{}.mix && compressor->sidechain == Compressor{}.sidechain ? 0 : sidechainVersion;
        return std::max({compressorVersion, ofSidechain, compressor->bassCut ? bassCutVersion : 0,
            compressor->autoGain ? autoGainVersion : 0});
    }
    if (const auto* eq = std::get_if<Eq>(&effect))
        return std::max({eqVersion, hasLaterBand(*eq) ? eqTypesVersion : 0,
            hasNonStereoBand(*eq) ? eqPartVersion : 0, hasBandThreshold(*eq) ? eqThresholdVersion : 0});
    if (const auto* drive = std::get_if<TubeDrive>(&effect))
        return std::max({tubeDriveVersion,
            drive->volume > oldTopOfTubeDrive ? louderTubeDriveVersion : 0,
            drive->cleanBass || drive->mode != TubeDrive::Mode::tube ? tubeDriveModesVersion : 0});
    if (const auto* pumper = std::get_if<Pumper>(&effect))
        return std::max({pumperVersion,
            pumper->steps.isWhole() ? 0 : partsOfStepVersion,
            pumper->sidechain == Pumper{}.sidechain ? 0 : pumperSidechainVersion,
            pumper->bassOnly ? pumperBassVersion : 0,
            pumper->customCurve ? pumperCurveVersion : 0});
    if (const auto* gate = std::get_if<Gate>(&effect))
        return std::max({gateVersion,
            gate->range == Gate{}.range ? 0 : gateRangeVersion,
            gate->sidechain == Gate{}.sidechain ? 0 : gateSidechainVersion});
    if (const auto* tremolo = std::get_if<Tremolo>(&effect))
        return std::max({tremoloVersion,
            tremolo->steps.isWhole() ? 0 : partsOfStepVersion,
            hasStepRhythm(*tremolo) ? tremoloStepsVersion : 0});
    if (const auto* amp = std::get_if<Amp>(&effect)) {
        int version = ampVersion;
        switch (amp->model) {
        case Amp::Model::britishCrunch:
            version = amp->sweetSpot == Amp{}.sweetSpot ? ampVersion : sweetSpotVersion;
            break;
        case Amp::Model::acoustic:
        case Amp::Model::metal:
        case Amp::Model::bass:
        case Amp::Model::tinyRadio:
            version = ampModelVersion;
            break;
        case Amp::Model::americanClean:
        case Amp::Model::americanTweed:
        case Amp::Model::britishChime:
            version = moreAmpModelsVersion;
            break;
        }
        if (amp->box != Amp::Box::standard || amp->mic != Amp::Mic::nearCenter)
            version = std::max(version, ampCabMicVersion);
        return version;
    }
    if (const auto* fuzz = std::get_if<Fuzz>(&effect))
        return fuzz->octave != FuzzOctave{0} || fuzz->starve != FuzzStarve{0}
            ? fuzzOctaveStarveVersion : fuzzVersion;
    if (std::holds_alternative<TinySpeaker>(effect))
        return tinySpeakerVersion;
    if (std::holds_alternative<Crusher>(effect))
        return crusherVersion;
    if (std::holds_alternative<Vinyl>(effect))
        return vinylVersion;
    if (std::holds_alternative<Distortion>(effect))
        return distortionVersion;
    if (std::holds_alternative<RingMod>(effect))
        return ringModVersion;
    if (std::holds_alternative<Chorus>(effect))
        return chorusVersion;
    if (std::holds_alternative<Stutter>(effect))
        return stutterVersion;
    if (std::holds_alternative<Flanger>(effect))
        return flangerVersion;
    if (std::holds_alternative<Maximizer>(effect))
        return maximizerVersion;
    return effectsVersion;
}

int versionFor(const Effect& effect)
{
    const int base = versionOfKind(effect);
    const EffectMix* mix = stripMixOf(effect);
    return mix != nullptr && *mix != EffectMix{EffectMix::highest} ? std::max(base, effectMixVersion) : base;
}

/// All other songs say nothing about it, so their files stay as they always were.
bool knowsKeptSounds(const Song& song)
{
    return std::ranges::any_of(song.instruments,
                               [&](const Instrument& instrument) { return song.originOf(instrument).isKept(); });
}

bool knowsStatesOfKeptSounds(const Song& song)
{
    return std::ranges::any_of(song.instruments, [&](const Instrument& instrument) {
        const SoundOrigin origin = song.originOf(instrument);
        return origin.isKept() && !origin.state.empty();
    });
}

/// Remembers whether everything it wrote kept to the limits, and writes no more once it did not.
class FileWriter {
public:
    explicit FileWriter(const SoundRules& soundRules) : rules(soundRules) {}

    void beginFile(const FileKind& kind, int version);
    void writeSong(const Song& song);
    void writeSound(const Instrument& sound);
    void writePreset(const NamedEffect& preset);

    std::optional<std::string> finish();

private:
    void writeSongFields(const Song& song);
    void writeShape();
    void writeTrack(const TrackSettings& track);
    void writeTrackGroups(const Song& song);
    void writeEffects(std::span<const Effect> effects, const GoalsInFile& goals = {});
    void writeKind(std::string_view kind, bool isOn);
    void writeDuck(DuckAmount duck);
    void writeMix(EffectMix mix);
    void writeEffect(const NoEffect&) {}
    void writeEffect(const Delay& delay);
    void writeEffect(const Reverb& reverb);
    void writeEffect(const TrackFilter& filter);
    void writeWobble(const TrackFilter& filter);
    void writeEffect(const Compressor& compressor);
    void writeEffect(const Eq& eq);
    void writeEffect(const TubeDrive& drive);
    void writeEffect(const Pumper& pumper);
    void writeEffect(const Stutter& stutter);
    void writeEffect(const Gate& gate);
    void writeEffect(const Tremolo& tremolo);
    void writeEffect(const Amp& amp);
    void writeEffect(const Fuzz& fuzz);
    void writeEffect(const TinySpeaker& pedal);
    void writeEffect(const Crusher& crusher);
    void writeEffect(const Vinyl& vinyl);
    void writeEffect(const Distortion& distortion);
    void writeEffect(const RingMod& ringMod);
    void writeEffect(const Chorus& chorus);
    void writeEffect(const Flanger& flanger);
    void writeEffect(const Maximizer& maximizer);
    void writeInstrument(int number, const Instrument& sound, bool arpIsPlayed, const SoundOrigin& origin);
    void writeOrigin(const SoundOrigin& origin);
    void writeSavedSounds(const std::vector<Instrument>& sounds);
    void writeSoundFields(const Instrument& sound, bool arpIsPlayed);
    void writeSettings(const Instrument& sound, bool arpIsPlayed);
    void writeOscillators(const Instrument& sound, std::size_t& unknownBytes);
    void writeSettings(const SoundSettings& settings, const SoundRules& known, bool arpIsPlayed,
                       std::size_t& unknownBytes);
    void writeSetting(const SettingRule* rule, const ControlValue& value, std::size_t mostSize);
    void writePattern(const Pattern& pattern);
    void writeCell(SlotPosition position, const Slot& slot);
    void writeArp(const ArpPitches& arp);
    void writeAutomation(const Automation& automation);
    void writeChanges(const ControlChanges& changes);
    void writeColumn(const Column& column);

    void text(std::string_view name, std::string_view value);
    void whole(std::string_view name, int value);
    template <typename Length>
    void steps(std::string_view name, Length value);
    void flag(std::string_view name, bool value);
    void colour(std::string_view name, const std::optional<OwnColour>& value);

    bool canGoOn();

    const SoundRules& rules;
    JsonWriter json;
    std::size_t unknownAutomationBytes = 0;
    bool withinLimits = true;
};

bool isUnknown(const SettingRule* rule, ControlValue value)
{
    return !rule || (!isOldPulse(*rule, value) && makeFit(*rule, value) == SettingFit::unknownChoice);
}

void FileWriter::beginFile(const FileKind& kind, int version)
{
    json.beginObject();
    text("format", kind.format);
    whole("formatVersion", version);
    whole("oldestReader", kind.oldestReader);
    text("savedBy", std::string(neutralName) + " " ICONSEQUENCE_VERSION);
}

std::optional<std::string> FileWriter::finish()
{
    if (!canGoOn())
        return std::nullopt;
    json.endObject();
    std::string written = std::move(json).take();
    return written.size() <= largestFile ? std::optional(std::move(written)) : std::nullopt;
}

bool FileWriter::canGoOn()
{
    withinLimits = withinLimits && json.deepestLevel() <= deepestLevel && json.size() <= largestFile;
    return withinLimits;
}

void FileWriter::writeSong(const Song& song)
{
    writeSongFields(song);
    writeShape();

    json.name("tracks");
    json.beginList();
    for (const TrackSettings& track : song.tracks)
        writeTrack(track);
    json.endList();

    if (usesTrackGroups(song))
        writeTrackGroups(song);
    if (usesEffects(song))
        writeEffects(song.effects, goalsInFile(song));

    json.name("master");
    json.beginObject();
    whole("volume", song.masterVolume.value());
    if (hasMasterEffect(song))
        writeEffects(song.masterEffects);
    json.endObject();

    json.name("instruments");
    json.beginList();
    const ArpeggiatorUse use(song);
    const bool saysOrigins = knowsKeptSounds(song);
    const SoundOrigin nothingToSay{.place = SoundOrigin::Place::none};
    for (std::size_t index = 0; index < song.instruments.size() && canGoOn(); ++index) {
        const int number = static_cast<int>(index) + InstrumentNumber::lowest;
        const Instrument& instrument = song.instruments[index];
        writeInstrument(number, instrument, use.has(number), saysOrigins ? song.originOf(instrument) : nothingToSay);
    }
    json.endList();

    if (!song.savedSounds.empty())
        writeSavedSounds(song.savedSounds);

    json.name("patterns");
    json.beginList();
    for (const Pattern& pattern : song.patterns)
        if (canGoOn())
            writePattern(pattern);
    json.endList();

    json.name("order");
    json.beginList();
    for (const Column& column : song.order)
        writeColumn(column);
    json.endList();
}

void FileWriter::writeSongFields(const Song& song)
{
    json.name("song");
    json.beginObject();
    text("title", song.name);
    text("author", song.author);
    text("comment", song.comment);
    whole("tempo", song.tempo.value());
    whole("shuffle", song.shuffle.value());
    if (song.trackLock)
        flag("instrumentTrackLock", true);
    if (song.pads != PadAssignments{}) {
        json.name("padAssignments");
        json.beginList();
        for (int n = 1; n <= trackCount; ++n)
            json.whole(song.pads.assigned(PadNumber{n}).value());
        json.endList();
    }
    json.endObject();
}

void FileWriter::writeShape()
{
    json.name("shape");
    json.beginObject();
    whole("rows", rowCount);
    whole("tracksInPattern", tracksInPattern);
    whole("steps", stepCount);
    json.endObject();
}

/// The number of the pattern in each row, or null for an empty slot.
void FileWriter::writeColumn(const Column& column)
{
    json.beginList();
    for (const auto& pattern : column.patterns) {
        if (pattern)
            json.whole(shownNumber(*pattern));
        else
            json.nothing();
    }
    json.endList();
}

void FileWriter::writeTrack(const TrackSettings& track)
{
    json.beginObject();
    whole("volume", track.volume.value());
    flag("mute", track.mute);
    flag("solo", track.solo);
    if (track.sends != noSends) {
        json.name("sends");
        json.beginList();
        for (const Volume amount : track.sends)
            json.whole(amount.value());
        json.endList();
    }
    json.endObject();
}

void FileWriter::writePreset(const NamedEffect& preset)
{
    text("name", preset.name);
    std::visit([this](const auto& effect) { writeEffect(effect); }, preset.settings);
}

/// From the top row of patterns down.
void FileWriter::writeTrackGroups(const Song& song)
{
    json.name("trackGroups");
    json.beginList();
    for (const TrackGroupSettings& group : song.trackGroups) {
        json.beginObject();
        whole("volume", group.volume.value());
        flag("mute", group.mute);
        flag("solo", group.solo);
        if (std::ranges::any_of(group.effects, isAnyEffect))
            writeEffects(group.effects);
        json.endObject();
    }
    json.endList();
}

/// Only the places that hold something. Only FX 1 to 8 can have goals.
void FileWriter::writeEffects(std::span<const Effect> effects, const GoalsInFile& goals)
{
    json.name("effects");
    json.beginList();
    for (std::size_t place = 0; place < effects.size(); ++place) {
        if (std::holds_alternative<NoEffect>(effects[place]))
            continue;
        json.beginObject();
        whole("place", static_cast<int>(place) + 1);
        std::visit([this](const auto& effect) { writeEffect(effect); }, effects[place]);
        if (!goals.at(place).empty())
            text(goesToField, goals.at(place));
        json.endObject();
    }
    json.endList();
}

void FileWriter::writeKind(std::string_view kind, bool isOn)
{
    text("kind", kind);
    if (!isOn)
        flag("on", false);
}

void FileWriter::writeDuck(DuckAmount duck)
{
    if (duck != Delay{}.duck) // Older apps do not know the field.
        whole("duck", duck.value());
}

void FileWriter::writeMix(EffectMix mix)
{
    if (mix != EffectMix{EffectMix::highest}) // Older apps do not know the field.
        whole("mix", mix.value());
}

void FileWriter::writeEffect(const Delay& delay)
{
    writeKind("delay", delay.isOn);
    json.name("settings");
    json.beginObject();
    steps("left", delay.left);
    steps("right", delay.right);
    whole("repeats", delay.repeats.value());
    whole("high_cut", delay.highCut.value());
    whole("volume", delay.volume.value());
    writeDuck(delay.duck);
    if (delay.pingPong)
        flag("ping_pong", true);
    if (delay.tape != Delay{}.tape)
        whole("tape", delay.tape.value());
    json.endObject();
}

void FileWriter::writeEffect(const Reverb& reverb)
{
    writeKind("reverb", reverb.isOn);
    json.name("settings");
    json.beginObject();
    whole("length_ms", reverb.length.value());
    flag("gap_sync", reverb.gapSync);
    whole("gap_ms", reverb.gap.value());
    json.name("gap_steps");
    json.number(reverb.gapSteps.value() / 10.0);
    whole("low_cut", reverb.lowCut.value());
    whole("high_cut", reverb.highCut.value());
    whole("volume", reverb.volume.value());
    writeDuck(reverb.duck);
    if (reverb.shimmer != Reverb{}.shimmer)
        whole("shimmer", reverb.shimmer.value());
    json.endObject();
}

void FileWriter::writeEffect(const TrackFilter& filter)
{
    writeKind("filter", filter.isOn);
    json.name("settings");
    json.beginObject();
    text("type", nameInFile(filter.type));
    whole("cutoff", filter.cutoff.value());
    whole("resonance", filter.resonance.value());
    if (filter.gain != TrackFilter{}.gain) { // Older apps do not know the field.
        json.name("gain");
        json.number(filter.gain.value() / 2.0);
    }
    if (filter.slope != TrackFilter{}.slope) // The same.
        whole("slope", decibelsPerOctave(filter.slope));
    writeWobble(filter);
    if (filter.follow != TrackFilter{}.follow)
        whole("follow", filter.follow.value());
    if (filter.sidechain != TrackFilter{}.sidechain)
        whole("sidechain", filter.sidechain.value());
    writeMix(filter.mix);
    json.endObject();
}

/// Each of the fields only when it is not as in a new filter.
void FileWriter::writeWobble(const TrackFilter& filter)
{
    constexpr TrackFilter usual;
    if (filter.wobble != usual.wobble)
        whole("wobble", filter.wobble.value());
    if (filter.shape != usual.shape)
        text("shape", nameInFile(filter.shape));
    if (filter.sync != usual.sync)
        flag("sync", filter.sync);
    if (filter.steps != usual.steps)
        steps("speed_steps", filter.steps);
    if (filter.speed != usual.speed) {
        json.name("speed_hz");
        json.number(filter.speed.value() / 100.0);
    }
}

void FileWriter::writeEffect(const Compressor& compressor)
{
    writeKind("compressor", compressor.isOn);
    json.name("settings");
    json.beginObject();
    whole("threshold", compressor.threshold.value());
    json.name("ratio");
    json.number(compressor.ratio.value() / 2.0);
    whole("attack_ms", compressor.attack.value());
    whole("release_ms", compressor.release.value());
    json.name("gain");
    json.number(compressor.gain.value() / 2.0);
    if (compressor.mix != Compressor{}.mix) // Older apps do not know these fields.
        whole("mix", compressor.mix.value());
    if (compressor.sidechain != Compressor{}.sidechain)
        whole("sidechain", compressor.sidechain.value());
    if (compressor.bassCut)
        whole("bass_cut", compressor.bassCut->value());
    if (compressor.autoGain)
        flag("auto_gain", true);
    json.endObject();
}

void FileWriter::writeEffect(const Eq& eq)
{
    writeKind("eq", eq.isOn);
    json.name("settings");
    json.beginObject();
    json.name("bands");
    json.beginList();
    for (std::size_t number = 0; number < eq.bands.size(); ++number) {
        const EqBand& band = eq.bands[number];
        json.beginObject();
        text("type", nameInFile(band.type, number));
        whole("frequency", band.frequency.value());
        json.name("gain");
        json.number(band.gain.value() / 2.0);
        json.name("q");
        json.number(band.q.value() / 10.0);
        if (band.slope != EqBand{}.slope) // Older apps do not know these fields.
            whole("slope", decibelsPerOctave(band.slope));
        if (band.shift != EqBand{}.shift)
            whole("shift", band.shift.value());
        if (band.part != EqBand{}.part)
            text("part", nameOfPart(band.part));
        if (band.threshold)
            whole("threshold", band.threshold->value());
        json.endObject();
    }
    json.endList();
    writeMix(eq.mix);
    json.endObject();
}

void FileWriter::writeEffect(const TubeDrive& drive)
{
    writeKind("tube_drive", drive.isOn);
    json.name("settings");
    json.beginObject();
    whole("drive", drive.drive.value());
    whole("tone", drive.tone.value());
    if (drive.cleanBass) // Older apps do not know these two.
        whole("clean_bass", drive.cleanBass->value());
    json.name("volume");
    json.number(drive.volume.value() / 2.0);
    if (drive.mode != TubeDrive::Mode::tube)
        text("mode", nameInFile(drive.mode));
    writeMix(drive.mix);
    json.endObject();
}

void FileWriter::writeEffect(const Pumper& pumper)
{
    writeKind("pumper", pumper.isOn);
    json.name("settings");
    json.beginObject();
    flag("sync", pumper.sync);
    steps("speed_steps", pumper.steps);
    json.name("speed_hz");
    json.number(pumper.speed.value() / 10.0);
    whole("depth", pumper.depth.value());
    whole("attack", pumper.attack.value());
    whole("hold", pumper.hold.value());
    whole("release", pumper.release.value());
    whole("shape", pumper.shape.value());
    whole("shift", pumper.shift.value());
    if (pumper.sidechain != Pumper{}.sidechain) // Older apps do not know this field.
        whole("sidechain", pumper.sidechain.value());
    if (pumper.bassOnly)
        whole("bass_only", pumper.bassOnly->value());
    if (pumper.customCurve) {
        json.name("custom_curve");
        json.beginList();
        for (const PumperCurvePoint& point : pumper.customCurve->active()) {
            json.beginObject();
            whole("x", point.x.value());
            whole("y", point.y.value());
            json.endObject();
        }
        json.endList();
    }
    writeMix(pumper.mix);
    json.endObject();
}

void FileWriter::writeEffect(const Stutter& s)
{
    writeKind("stutter", s.isOn);
    json.name("settings");
    json.beginObject();
    whole("length", s.length.value());
    whole("every", s.every.value());
    whole("chance", s.chance.value());
    whole("pitch", s.pitch.value());
    whole("fade", s.fade.value());
    whole("slow_down", s.slowDown.value());
    flag("reverse", s.reverse);
    flag("chop", s.chop);
    writeMix(s.mix);
    json.endObject();
}

void FileWriter::writeEffect(const Gate& gate)
{
    writeKind("gate", gate.isOn);
    json.name("settings");
    json.beginObject();
    whole("threshold", gate.threshold.value());
    whole("attack_ms", gate.attack.value());
    whole("hold_ms", gate.hold.value());
    whole("release_ms", gate.release.value());
    if (gate.range != Gate{}.range) // Older apps do not know these two.
        whole("range", gate.range.value());
    if (gate.sidechain != Gate{}.sidechain)
        whole("sidechain", gate.sidechain.value());
    writeMix(gate.mix);
    json.endObject();
}

void FileWriter::writeEffect(const Tremolo& tremolo)
{
    writeKind("tremolo", tremolo.isOn);
    json.name("settings");
    json.beginObject();
    flag("sync", tremolo.sync);
    steps("speed_steps", tremolo.steps);
    json.name("speed_hz");
    json.number(tremolo.speed.value() / 10.0);
    whole("depth", tremolo.depth.value());
    whole("shape", tremolo.shape.value());
    whole("stereo", tremolo.stereo.value());
    constexpr Tremolo usual;
    if (tremolo.useSteps != usual.useSteps) // Older apps do not know these fields.
        flag("steps", tremolo.useSteps);
    if (tremolo.patternLength != usual.patternLength)
        whole("pattern_length", stepCountOf(tremolo.patternLength));
    if (tremolo.stepLevels != usual.stepLevels) {
        json.name("step_levels");
        json.beginList();
        for (const TremoloStepLevel level : tremolo.stepLevels)
            json.whole(level.value());
        json.endList();
    }
    writeMix(tremolo.mix);
    json.endObject();
}

void FileWriter::writeEffect(const Amp& amp)
{
    writeKind("amp", amp.isOn);
    json.name("settings");
    json.beginObject();
    whole("gain", amp.gain.value());
    whole("bass", amp.bass.value());
    whole("mid", amp.mid.value());
    whole("treble", amp.treble.value());
    json.name("volume");
    json.number(amp.volume.value() / 2.0);
    if (amp.sweetSpot != Amp{}.sweetSpot) // Older apps do not know the field.
        whole("sweet_spot", amp.sweetSpot.value());
    if (amp.model != Amp{}.model)
        text("model", nameInFile(amp.model));
    if (amp.box != Amp{}.box)
        text("box", nameInFile(amp.box));
    if (amp.mic != Amp{}.mic)
        text("mic", nameInFile(amp.mic));
    writeMix(amp.mix);
    json.endObject();
}

void FileWriter::writeEffect(const Fuzz& fuzz)
{
    writeKind("fuzz", fuzz.isOn);
    json.name("settings");
    json.beginObject();
    whole("drive", fuzz.drive.value());
    whole("fuzz", fuzz.fuzz.value());
    if (fuzz.octave != Fuzz{}.octave) // Older apps do not know these two.
        whole("octave", fuzz.octave.value());
    if (fuzz.starve != Fuzz{}.starve)
        whole("starve", fuzz.starve.value());
    whole("tone", fuzz.tone.value());
    json.name("volume");
    json.number(fuzz.volume.value() / 2.0);
    writeMix(fuzz.mix);
    json.endObject();
}

void FileWriter::writeEffect(const TinySpeaker& pedal)
{
    writeKind("tiny_speaker", pedal.isOn);
    json.name("settings");
    json.beginObject();
    text("speaker", nameInFile(pedal.speaker));
    whole("size", pedal.size.value());
    whole("dirt", pedal.dirt.value());
    whole("battery", pedal.battery.value());
    whole("noise", pedal.noise.value());
    json.name("volume");
    json.number(pedal.volume.value() / 10.0);
    writeMix(pedal.mix);
    json.endObject();
}

void FileWriter::writeEffect(const Crusher& crusher)
{
    writeKind("crusher", crusher.isOn);
    json.name("settings");
    json.beginObject();
    whole("bits", crusher.bits.value());
    whole("rate_hz", crusher.rate.value());
    whole("jitter", crusher.jitter.value());
    whole("tone", crusher.tone.value());
    if (crusher.cleanBass)
        whole("clean_bass", crusher.cleanBass->value());
    json.name("volume");
    json.number(crusher.volume.value() / 2.0);
    writeMix(crusher.mix);
    json.endObject();
}

void FileWriter::writeEffect(const Vinyl& vinyl)
{
    writeKind("vinyl", vinyl.isOn);
    json.name("settings");
    json.beginObject();
    whole("year", vinyl.year.value());
    whole("wear", vinyl.wear.value());
    whole("crackle", vinyl.crackle.value());
    whole("warp", vinyl.warp.value());
    whole("noise", vinyl.noise.value());
    whole("mix", vinyl.mix.value());
    flag("stop", vinyl.stop);
    json.endObject();
}

void FileWriter::writeEffect(const Distortion& distortion)
{
    writeKind("distortion", distortion.isOn);
    json.name("settings");
    json.beginObject();
    whole("gain", distortion.gain.value());
    whole("bass", distortion.bass.value());
    whole("treble", distortion.treble.value());
    whole("scoop", distortion.scoop.value());
    whole("sweet_spot", distortion.sweetSpot.value());
    json.name("volume");
    json.number(distortion.volume.value() / 2.0);
    whole("magic", distortion.magic.value());
    text("ball", distortion.ball == Distortion::Ball::shoot ? "shoot" : "roll");
    flag("sync", distortion.sync);
    steps("speed_steps", distortion.steps);
    json.name("speed_hz");
    json.number(distortion.speed.value() / 10.0);
    writeMix(distortion.mix);
    json.endObject();
}

void FileWriter::writeEffect(const RingMod& ringMod)
{
    writeKind("ring_mod", ringMod.isOn);
    json.name("settings");
    json.beginObject();
    whole("frequency_hz", ringMod.frequency.value());
    whole("transpose", ringMod.transpose.value());
    whole("wave", ringMod.wave.value());
    const std::string_view dir = ringMod.direction == RingMod::Direction::up ? "up"
        : ringMod.direction == RingMod::Direction::down                      ? "down"
                                                                             : "both";
    text("direction", dir);
    whole("wobble", ringMod.wobble.value());
    flag("sync", ringMod.sync);
    steps("speed_steps", ringMod.steps);
    json.name("speed_hz");
    json.number(ringMod.speed.value() / 100.0);
    flag("follow_notes", ringMod.followNotes);
    whole("mix", ringMod.mix.value());
    json.endObject();
}

void FileWriter::writeEffect(const Chorus& chorus)
{
    writeKind("chorus", chorus.isOn);
    json.name("settings");
    json.beginObject();
    flag("sync", chorus.sync);
    steps("speed_steps", chorus.steps);
    json.name("speed_hz");
    json.number(chorus.speed.value() / 100.0);
    whole("depth", chorus.depth.value());
    whole("voices", chorus.voices.value());
    whole("stereo", chorus.stereo.value());
    if (chorus.cleanBass)
        whole("clean_bass", chorus.cleanBass->value());
    flag("warm", chorus.warm);
    whole("mix", chorus.mix.value());
    json.endObject();
}

void FileWriter::writeEffect(const Flanger& flanger)
{
    writeKind("flanger", flanger.isOn);
    json.name("settings");
    json.beginObject();
    flag("sync", flanger.sync);
    steps("speed_steps", flanger.steps);
    json.name("speed_hz");
    json.number(flanger.speed.value() / 100.0);
    whole("depth", flanger.depth.value());
    json.name("delay_ms");
    json.number(flanger.delay.value() / 10.0);
    whole("feedback", flanger.feedback.value());
    whole("stereo", flanger.stereo.value());
    whole("mix", flanger.mix.value());
    flag("through_zero", flanger.throughZero);
    json.endObject();
}

void FileWriter::writeEffect(const Maximizer& maximizer)
{
    writeKind("maximizer", maximizer.isOn);
    json.name("settings");
    json.beginObject();
    json.name("loudness");
    json.number(maximizer.loudness.value() / 2.0);
    json.name("ceiling");
    json.number(maximizer.ceiling.value() / 2.0);
    whole("release_ms", maximizer.release.value());
    json.endObject();
}

void FileWriter::writeInstrument(int number, const Instrument& sound, bool arpIsPlayed, const SoundOrigin& origin)
{
    json.beginObject();
    whole("number", number);
    colour("colour", sound.colour);
    writeOrigin(origin);
    writeSoundFields(sound, arpIsPlayed);
    json.endObject();
}

/// Without the field, the instrument belongs to none. An empty field says that nobody knows.
void FileWriter::writeOrigin(const SoundOrigin& origin)
{
    if (origin.place == SoundOrigin::Place::none)
        return;
    json.name("from");
    json.beginObject();
    if (origin.isKept()) {
        text("place", nameInFile(origin.place));
        text("name", origin.name);
        if (!origin.state.empty())
            text("state", origin.state);
    }
    json.endObject();
}

void FileWriter::writeSavedSounds(const std::vector<Instrument>& sounds)
{
    json.name("savedSounds");
    json.beginList();
    for (const Instrument& sound : sounds) {
        if (!canGoOn())
            break;
        json.beginObject();
        writeSoundFields(sound, false);
        json.endObject();
    }
    json.endList();
}

void FileWriter::writeSound(const Instrument& sound)
{
    json.name("sound");
    json.beginObject();
    writeSoundFields(sound, false);
    json.endObject();
}

void FileWriter::writeSoundFields(const Instrument& sound, bool arpIsPlayed)
{
    text("name", sound.name);
    flag("drum", sound.isDrum);
    whole("synthVersion", sound.synthVersion.value());
    writeSettings(sound, arpIsPlayed);
}

void FileWriter::writeSettings(const Instrument& sound, bool arpIsPlayed)
{
    json.name("settings");
    json.beginObject();
    std::size_t unknownBytes = 0;
    writeSettings(sound.controls, rules, arpIsPlayed, unknownBytes);
    if (hasOtherOscillators(sound))
        writeOscillators(sound, unknownBytes);
    json.endObject();
    withinLimits = withinLimits && unknownBytes <= mostUnknownBytes;
}

/// Null for one that was never on, and nothing at all after the last one that was.
void FileWriter::writeOscillators(const Instrument& sound, std::size_t& unknownBytes)
{
    const SoundRules rulesOfOthers = rulesOfOscillator(rules);
    json.name(oscillatorList);
    json.beginList();
    std::size_t left = sound.otherOscillators.size();
    while (sound.otherOscillators[left - 1].empty())
        --left;
    for (const SoundSettings& oscillator : std::span(sound.otherOscillators).first(left)) {
        if (oscillator.empty()) {
            json.nothing();
            continue;
        }
        json.beginObject();
        writeSettings(oscillator, rulesOfOthers, false, unknownBytes);
        json.endObject();
    }
    json.endList();
}

void FileWriter::writeSettings(const SoundSettings& settings, const SoundRules& known, bool arpIsPlayed,
                               std::size_t& unknownBytes)
{
    bool first = true;
    for (const auto& [id, value] : settingsForFile(settings, known, arpIsPlayed)) {
        const SettingRule* rule = ruleForName(id, known);
        const bool counts = isUnknown(rule, value) || std::holds_alternative<DrawnWave>(value); // As older releases do.
        if (counts && unknownBytes + leastBytesInSong(id, value) > mostUnknownBytes) {
            withinLimits = false;
            return;
        }
        const std::size_t before = json.size();
        json.name(id);
        writeSetting(rule, value, before + mostUnknownBytes);
        // The first setting has no comma before it, but leaving it out would save the one after it.
        if (counts)
            unknownBytes += json.size() - before + (first ? 1 : 0);
        first = false;
    }
}

void FileWriter::writeSetting(const SettingRule* rule, const ControlValue& value, std::size_t mostSize)
{
    if (const auto* unknown = std::get_if<UnknownValue>(&value))
        json.compact(unknown->json, mostSize);
    else if (const auto* wave = std::get_if<DrawnWave>(&value))
        json.compact(drawnWaveText(*wave), mostSize);
    else if (const auto* choice = std::get_if<std::string>(&value))
        json.text(*choice);
    else if (const double number = std::get<double>(value);
             rule && ((rule->whole && rule->partsInOne == 1) || (rule->isStepLength && number == std::round(number))))
        json.whole(std::llround(number));
    else
        json.number(number);
}

void FileWriter::writePattern(const Pattern& pattern)
{
    json.beginObject();
    whole("number", shownNumber(pattern.id));
    colour("colour", pattern.colour);
    json.name("cells");
    json.beginList();
    for (int track = 0; track < tracksInPattern; ++track)
        for (int step = 0; step < stepCount; ++step)
            writeCell({track, step}, pattern.at({track, step}));
    json.endList();
    if (!pattern.automation.empty())
        writeAutomation(pattern.automation);
    json.endObject();
}

void FileWriter::writeAutomation(const Automation& automation)
{
    json.name("automation");
    json.beginList();
    for (const auto& [position, note] : automation) {
        json.beginObject();
        whole("track", position.track + 1);
        whole("step", position.step + 1);
        flag("glide", note.glide);
        writeChanges(note.changes);
        json.endObject();
    }
    json.endList();
}

void FileWriter::writeChanges(const ControlChanges& changes)
{
    json.name("changes");
    json.beginObject();
    for (const auto& [control, value] : changes) {
        const SettingRule* rule = ruleForControl(control, rules);
        const bool counts = isUnknown(rule, value);
        if (counts && unknownAutomationBytes + leastBytesInSong(control, value) > mostUnknownAutomationBytes)
            withinLimits = false;
        if (!withinLimits)
            break;
        const std::size_t before = json.size();
        json.name(control);
        if (const auto* word = std::get_if<std::string>(&value))
            json.text(wordInFile(control, *word));
        else
            writeSetting(rule, value, before + mostUnknownAutomationBytes);
        if (counts)
            unknownAutomationBytes += json.size() - before;
    }
    json.endObject();
    withinLimits = withinLimits && unknownAutomationBytes <= mostUnknownAutomationBytes;
}

void FileWriter::writeCell(SlotPosition position, const Slot& slot)
{
    if (std::holds_alternative<Empty>(slot))
        return;
    json.beginObject();
    whole("track", position.track + 1);
    whole("step", position.step + 1);
    if (const Note* note = std::get_if<Note>(&slot)) {
        text("type", "note");
        whole("pitch", note->pitch.value());
        whole("instrument", note->instrument.value());
        whole("velocity", note->velocity.value());
        flag("glide", note->glide);
        if (note->offset != NoteOffset{})
            whole("offset24", note->offset.parts());
        if (note->arp)
            writeArp(*note->arp);
    } else {
        text("type", std::holds_alternative<Stop>(slot) ? "stop" : "break");
    }
    json.endObject();
}

/// Always all five, so an arp note stays one also when only the first is left, which is the note itself.
void FileWriter::writeArp(const ArpPitches& arp)
{
    std::string list = "[";
    for (std::size_t place = 0; place < ArpPitches::count; ++place) {
        const auto semitones = arp.at(place);
        list += (place > 0 ? "," : "") + (semitones ? std::to_string(*semitones) : "\"off\"");
    }
    json.name("arpeggio");
    json.compact(list + ']', std::string::npos);
}

void FileWriter::text(std::string_view name, std::string_view value)
{
    json.name(name);
    json.text(value);
}

/// Whole ones have no decimals, as they always had.
template <typename Length>
void FileWriter::steps(std::string_view name, Length value)
{
    json.name(name);
    if (value.isWhole())
        json.whole(std::llround(value.inSteps()));
    else
        json.number(value.inSteps());
}

void FileWriter::whole(std::string_view name, int value)
{
    json.name(name);
    json.whole(value);
}

void FileWriter::flag(std::string_view name, bool value)
{
    json.name(name);
    json.flag(value);
}

/// Writes nothing when there is none.
void FileWriter::colour(std::string_view name, const std::optional<OwnColour>& value)
{
    if (value)
        text(name, colourText(*value));
}

/// Whether a setting is there that a file leaves out as long as nobody changes it.
bool hasLateSetting(const SoundSettings& settings, const SoundRules& rules)
{
    return std::ranges::any_of(rules.settings, [&](const SettingRule& rule) {
        const auto setting = settings.find(rule.id);
        return rule.leftOutUnlessChanged && !rule.ofArpeggiator && setting != settings.end()
            && setting->second != rule.whenMissing;
    });
}

/// The number of a choice that came later, and 0 for any other value.
int versionOfChoice(const SettingRule& rule, const ControlValue& value, const FileKind& kind)
{
    if (!isLaterChoice(rule, value))
        return 0;
    return rule.ofArpeggiator ? kind.laterSpeedVersion : kind.quickLfoVersion;
}

/// The highest one, also of the other oscillators.
int versionOfChoices(const Instrument& sound, const FileKind& kind, const SoundRules& rules)
{
    int version = 0;
    const auto lookAt = [&](const SoundSettings& settings) {
        for (const SettingRule& rule : rules.settings)
            if (const auto setting = settings.find(rule.id); setting != settings.end())
                version = std::max(version, versionOfChoice(rule, setting->second, kind));
    };
    lookAt(sound.controls);
    std::ranges::for_each(sound.otherOscillators, lookAt);
    return version;
}

/// The number of the newest thing in the sound, so that older releases open all other files without a message.
int versionFor(const Instrument& sound, const FileKind& kind, const SoundRules& rules, bool arpIsPlayed)
{
    if (const int version = versionOfChoices(sound, kind, rules); version != 0)
        return version;
    if (needsArpeggiatorInFile(sound.controls, rules, arpIsPlayed))
        return kind.arpeggiatorVersion;
    const auto hasDrawnWave = [](const SoundSettings& settings) {
        return settings.contains(std::string(drawnWaveSetting));
    };
    if (knowsDrawnWaves(rules)
        && (hasDrawnWave(sound.controls) || std::ranges::any_of(sound.otherOscillators, hasDrawnWave)))
        return kind.drawnWaveVersion;
    if (hasOtherOscillators(sound) || hasLateSetting(sound.controls, rules))
        return kind.oscillatorVersion;
    switch (widthInFile(sound.controls, rules)) {
    case WidthInFile::besidePulse:
        return kind.pulseWidthVersion;
    case WidthInFile::besideOtherWave:
        return kind.waveWidthVersion;
    case WidthInFile::inNameOfWave:
        break;
    }
    return kind.plainVersion;
}

int versionForNotes(const Pattern& pattern)
{
    int version = songFile.plainVersion;
    for (const TrackSlots& track : pattern.slots)
        for (const Slot& slot : track) {
            const auto* note = std::get_if<Note>(&slot);
            if (!note)
                continue;
            if (note->offset != NoteOffset{})
                return noteOffsetVersion;
            if (note->arp)
                version = songFile.arpeggiatorVersion;
        }
    return version;
}

bool fitsIntoSong(const Instrument& sound, const SoundRules& rules)
{
    Song song = makeNewSong();
    song.instruments = {sound};
    return writeFinishedSong(song, rules).has_value();
}

} // namespace

std::size_t leastBytesInSong(std::string_view id, const ControlValue& value)
{
    // A comma, a line break, 8 spaces, two quotes, a colon and a space.
    constexpr std::size_t around = 14;
    std::size_t bytes = around + id.size();
    if (const auto* unknown = std::get_if<UnknownValue>(&value))
        bytes += unknown->json.size();
    else if (const auto* wave = std::get_if<DrawnWave>(&value))
        bytes += drawnWaveText(*wave).size();
    else if (const auto* text = std::get_if<std::string>(&value))
        bytes += text->size() + 2;
    return bytes;
}

std::optional<std::string> writeFinishedSong(const Song& song, const SoundRules& rules)
{
    int version = song.trackLock ? trackLockVersion : songFile.plainVersion;
    for (const Pattern& pattern : song.patterns)
        for (const auto& [position, note] : pattern.automation) {
            version = std::max(version, automationVersion);
            for (const auto& [control, value] : note.changes) {
                version = std::max(version, versionOfChange(control, value));
                if (const SettingRule* rule = ruleForControl(control, rules))
                    version = std::max(version, versionOfChoice(*rule, value, songFile));
            }
        }
    for (const Pattern& pattern : song.patterns)
        version = std::max(version, versionForNotes(pattern));
    const ArpeggiatorUse use(song);
    int number = 0;
    for (const Instrument& sound : song.instruments)
        version = std::max(version, versionFor(sound, songFile, rules, use.has(++number)));
    for (const Instrument& sound : song.savedSounds)
        version = std::max(version, versionFor(sound, songFile, rules, false));
    if (usesTrackGroups(song))
        version = std::max(version, trackGroupsVersion);
    for (const TrackGroupSettings& group : song.trackGroups) {
        if (std::ranges::any_of(std::span(group.effects).subspan(oldGroupPlaceCount), isAnyEffect))
            version = std::max(version, moreGroupPlacesVersion);
        for (const Effect& effect : group.effects)
            if (isAnyEffect(effect))
                version = std::max({version, groupEffectsVersion, versionFor(effect)});
    }
    if (usesEffects(song))
        for (const Effect& effect : song.effects)
            version = std::max(version, versionFor(effect));
    if (song.effectGoals != EffectGoals{})
        version = std::max(version, effectGoalsVersion);
    if (usesEffectWays(song))
        version = std::max(version, effectWaysVersion);
    if (hasMasterEffect(song))
        for (const Effect& effect : song.masterEffects)
            version = std::max({version, masterEffectsVersion, versionFor(effect)});
    if (std::ranges::any_of(std::span(song.masterEffects).subspan(oldMasterPlaceCount), isAnyEffect))
        version = std::max(version, moreMasterPlacesVersion);
    if (knowsKeptSounds(song))
        version = std::max(version, knowsStatesOfKeptSounds(song) ? soundStateVersion : soundOriginVersion);
    FileWriter writer(rules);
    // Earlier readers drop group places 5 to 8 when saving a copy.
    FileKind kind = songFile;
    if (version >= moreGroupPlacesVersion)
        kind.oldestReader = moreGroupPlacesVersion;
    if (song.pads != PadAssignments{}) {
        version = std::max(version, padAssignmentsVersion);
        kind.oldestReader = padAssignmentsVersion;
    }
    // Older readers would discard the delay and play every note on the grid.
    if (version >= noteOffsetVersion)
        kind.oldestReader = noteOffsetVersion;
    writer.beginFile(kind, version);
    writer.writeSong(song);
    return writer.finish();
}

std::optional<std::string> writeFinishedSound(const Instrument& sound, const SoundRules& rules)
{
    if (!fitsIntoSong(sound, rules))
        return std::nullopt;
    FileWriter writer(rules);
    writer.beginFile(soundFile, versionFor(sound, soundFile, rules, false));
    writer.writeSound(sound);
    return writer.finish();
}

std::optional<std::string> writeFinishedPreset(const NamedEffect& preset)
{
    const SoundRules none;
    FileWriter writer(none);
    writer.beginFile(effectFile, versionFor(preset.settings));
    writer.writePreset(preset);
    return writer.finish();
}

} // namespace iconsequence
