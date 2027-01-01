#include "core/model/Racks.h"
#include "songfile/format/AmpNames.h"
#include "songfile/format/ArpeggiatorUse.h"
#include "songfile/format/AutomationRules.h"
#include "songfile/format/BandNames.h"
#include "songfile/format/CleanText.h"
#include "songfile/format/EffectText.h"
#include "songfile/format/FieldReader.h"
#include "songfile/format/FileLimits.h"
#include "songfile/format/FileNotes.h"
#include "songfile/format/FileWriter.h"
#include "songfile/format/FilterNames.h"
#include "songfile/format/GoalNames.h"
#include "songfile/format/OldSongs.h"
#include "songfile/format/OriginNames.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundReader.h"
#include "songfile/format/SoundText.h"
#include "songfile/format/TubeDriveNames.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <utility>
#include <vector>

namespace iconsequence {

namespace {

constexpr int highestPatternNumber = mostPatterns - 1;

/// `size` counts tracks or steps.
std::string count(int size, const std::string& thing)
{
    return std::to_string(size) + " " + thing + (size == 1 ? "" : "s");
}

std::string shapeInWords(int rows, int tracks, int steps)
{
    return count(rows, "row") + " of " + count(tracks, "track") + " with " + count(steps, "step");
}

/// The steps of a pattern in the file, by tracks. An old pattern has more of them than one of today.
using ReadTracks = std::array<TrackSlots, oldTrackCount>;
static_assert(tracksInPattern <= oldTrackCount);

/// What an automation note gives to a control, as the file has it. A control that this app does not have keeps its value as
/// text. Nothing comes back when that is longer than this.
std::optional<ControlValue> valueOfChange(JsonValue source, const SettingRule* rule, std::size_t mostBytes)
{
    if (!rule) {
        auto json = source.compactText(mostBytes);
        return json ? std::optional<ControlValue>(UnknownValue{std::move(*json)}) : std::nullopt;
    }
    if (const auto number = source.number())
        return *number;
    const auto text = source.text();
    if (!text || (rule->choices.empty() && *text != settingIsOff))
        return UnknownValue{}; // Of the wrong kind.
    return text->size() <= mostBytes ? std::optional<ControlValue>(std::string(*text)) : std::nullopt;
}

template <typename Choice>
Choice readChoice(FieldReader& fields, std::string_view name, std::initializer_list<Choice> all, Choice fallback)
{
    const JsonValue source = fields.any(name);
    for (const Choice choice : all)
        if (source.text() == nameInFile(choice))
            return choice;
    if (source.exists())
        fields.markRepaired(name);
    return fallback;
}

/// For a number that the file has with its decimals, while the song counts in parts of 1, such as tenths of a step.
template <typename Number>
Number readParts(FieldReader& fields, std::string_view name, Number fallback, double partsInOne)
{
    const JsonValue value = fields.any(name);
    const auto number = value.number();
    const double parts = std::clamp<double>(
        std::round(partsInOne * number.value_or(fallback.value() / partsInOne)), Number::lowest, Number::highest);
    if (value.exists() && (!number || *number != parts / partsInOne))
        fields.markRepaired(name);
    return Number(static_cast<int>(parts));
}

template <typename Length>
Length readSteps(FieldReader& fields, std::string_view name, Length fallback)
{
    const JsonValue value = fields.any(name);
    const auto number = value.number();
    const Length length = number ? Length::nearest(*number) : fallback;
    if (value.exists() && number != length.inSteps())
        fields.markRepaired(name);
    return length;
}

/// One that this app does not have counts as the first of `known`, which is that of a new effect. A file leaves that
/// one out.
template <typename Slope>
Slope readSlope(FieldReader& fields, std::initializer_list<Slope> known)
{
    if (!fields.has("slope"))
        return *known.begin();
    const auto number = fields.any("slope").number();
    for (const Slope slope : known)
        if (number == decibelsPerOctave(slope))
            return slope;
    fields.markRepaired("slope");
    return *known.begin();
}

EqBand::Part readPart(FieldReader& fields)
{
    using Part = EqBand::Part;
    const auto word = fields.any("part").text();
    if (word == "stereo")
        return Part::stereo;
    if (word == "middle")
        return Part::middle;
    if (word == "sides")
        return Part::sides;
    fields.markRepaired("part");
    return EqBand{}.part;
}

/// Reads the parts of a song file one after the other. It keeps the song within limits while it reads, so
/// that a small file cannot make a huge song.
class SongReader {
public:
    SongReader(FieldReader& source, const SoundRules& soundRules) : file(source), rules(soundRules) {}

    std::optional<Error> read();
    Effect readEffect(const std::string& part, FieldReader& fields);

    Song song;
    FileNotes notes;

private:
    std::optional<Error> readShape();
    bool readOrder(JsonValue list);
    std::optional<int> readPatternNumber(JsonValue value);
    void readColumn(JsonValue source);
    void readSongFields(JsonValue source);
    void readTracks();
    void readTrack(int track, JsonValue source);
    void readSends(Sends& sends, FieldReader& fields);
    void readTrackGroups();
    void readEffects();
    using GoalNames = std::array<std::optional<std::string>, effectPlaceCount>;
    void readEffects(std::span<Effect> effects, JsonValue list, const std::string& rack, GoalNames* goals = nullptr);
    void readGoals(const GoalNames& names);
    void leaveOut(const std::string& part, std::string_view kind);
    Delay readDelay(const std::string& part, JsonValue source);
    Reverb readReverb(const std::string& part, JsonValue source);
    TrackFilter readFilter(const std::string& part, JsonValue source);
    Compressor readCompressor(const std::string& part, JsonValue source);
    Eq readEq(const std::string& part, JsonValue source);
    void readEqBand(EqBand& band, std::size_t number, const std::string& part, JsonValue source);
    TubeDrive readTubeDrive(const std::string& part, JsonValue source);
    Pumper readPumper(const std::string& part, JsonValue source);
    Stutter readStutter(const std::string& part, JsonValue source);
    Gate readGate(const std::string& part, JsonValue source);
    Tremolo readTremolo(const std::string& part, JsonValue source);
    Amp readAmp(const std::string& part, JsonValue source);
    Fuzz readFuzz(const std::string& part, JsonValue source);
    TinySpeaker readTinySpeaker(const std::string& part, JsonValue source);
    Crusher readCrusher(const std::string& part, JsonValue source);
    Vinyl readVinyl(const std::string& part, JsonValue source);
    Distortion readDistortion(const std::string& part, JsonValue source);
    RingMod readRingMod(const std::string& part, JsonValue source);
    Chorus readChorus(const std::string& part, JsonValue source);
    Flanger readFlanger(const std::string& part, JsonValue source);
    Maximizer readMaximizer(const std::string& part, JsonValue source);
    void readMaster();
    bool readInstruments();
    void fillInstruments(std::map<int, Instrument> found, bool listMissing);
    SoundOrigin readOrigin(const std::string& part, FieldReader& fields);
    bool readSavedSounds();
    bool readPatterns(JsonValue list);
    ReadTracks readPattern(int number, FieldReader& fields);
    std::optional<Slot> readSlot(FieldReader& fields);
    std::optional<ArpPitches> readArp(FieldReader& fields);
    bool readAutomation(const std::string& part, JsonValue list, Automation& automation);
    bool readChanges(const std::string& part, JsonValue changes, ControlChanges& found, NameList& newer);

    int highestNumber() const { return isOld ? highestOldPatternNumber : highestPatternNumber; }
    int tracksInFile() const { return isOld ? oldTrackCount : trackCount; }

    FieldReader& file;
    const SoundRules& rules;
    bool isOld = false;        // From before there were rows.
    std::vector<int> oldOrder; // Only then.
    int placesWithoutPattern = 0;

    // Of all patterns together.
    int automationNotes = 0;
    int automationNotesLeftOut = 0;
    int changes = 0;
    int changesLeftOut = 0;
    std::size_t unknownAutomationBytes = 0; ///< Never more than FileWriter counts, which has the last word.
};

std::optional<Error> SongReader::read()
{
    if (auto refused = readHead(file, songFile, notes))
        return refused;
    isOld = notes.isFileOlder();
    if constexpr (!opensOldSongs)
        if (isOld)
            return Error{ErrorKind::refused, "This song comes from an older version of " ICONSEQUENCE_PRODUCT_NAME
                                             " and cannot be opened. The file stays as it is."};
    notes.report.convertedShape = isOld;
    if (!isOld)
        if (auto refused = readShape())
            return refused;
    const JsonValue songFields = file.object("song");
    const JsonValue patterns = file.list("patterns");
    const JsonValue order = file.list("order");
    if (!songFields.exists() || !patterns.exists() || !order.exists())
        return damagedFile(songFile);
    if (!readOrder(order))
        return tooBigToOpen(songFile);
    if (song.order.empty() && oldOrder.empty())
        return damagedFile(songFile);

    readSongFields(songFields);
    readTracks();
    readTrackGroups();
    readEffects();
    readMaster();
    if (!readInstruments() || !readSavedSounds())
        return tooBigToOpen(songFile);
    if (!readPatterns(patterns))
        return tooBigToOpen(songFile);
    notes.add("The file", file);
    return std::nullopt;
}

/// This app shows one shape only. A song with another one is not damaged, so it is refused and not repaired.
std::optional<Error> SongReader::readShape()
{
    const JsonValue source = file.object("shape");
    FieldReader fields(source, {"rows", "tracksInPattern", "steps"});
    constexpr int most = 1'000'000;
    const auto rows = fields.exact("rows", 1, most);
    const auto tracks = fields.exact("tracksInPattern", 1, most);
    const auto steps = fields.exact("steps", 1, most);
    if (!rows || !tracks || !steps)
        return damagedFile(songFile);
    if (*rows != rowCount || *tracks != tracksInPattern || *steps != stepCount)
        return Error{ErrorKind::refused,
                     "This song has " + shapeInWords(*rows, *tracks, *steps) + ". This version of "
                         ICONSEQUENCE_PRODUCT_NAME " opens songs that have "
                         + shapeInWords(rowCount, tracksInPattern, stepCount) + ". The file stays as it is."};
    notes.add("The shape", fields);
    return std::nullopt;
}

/// Whether the order is short enough.
bool SongReader::readOrder(JsonValue list)
{
    for (const JsonMember& entry : list.members()) {
        if (!isOld)
            readColumn(entry.value);
        else if (const auto number = readPatternNumber(entry.value))
            oldOrder.push_back(*number);
        else
            ++placesWithoutPattern;
        if (song.order.size() > mostOrderEntries || oldOrder.size() > mostOrderEntries)
            return false;
    }
    notes.addLeftOut(placesWithoutPattern, "position that named no pattern", "positions that named no pattern");
    return true;
}

/// Empty when the value names no pattern.
std::optional<int> SongReader::readPatternNumber(JsonValue value)
{
    const double number = std::round(value.number().value_or(-1));
    if (number < 0 || number > highestNumber())
        return std::nullopt;
    if (number != value.number())
        notes.addRepair("The order", "a number that was not whole");
    return static_cast<int>(number);
}

/// The numbers of the patterns in one column from the top row down, with null for an empty slot.
void SongReader::readColumn(JsonValue source)
{
    Column column;
    int row = 0;
    bool isWhole = source.members().size() == rowCount;
    for (const JsonMember& member : source.members()) {
        if (row == rowCount)
            break;
        const auto number = readPatternNumber(member.value);
        if (number)
            column.at(row) = patternWithNumber(*number);
        isWhole = isWhole && (number || member.value.isNothing());
        ++row;
    }
    if (column.isEmpty()) {
        ++placesWithoutPattern;
        return;
    }
    if (!isWhole)
        notes.addRepair("The order", "a slot that was not right");
    song.order.push_back(column);
}

void SongReader::readSongFields(JsonValue source)
{
    FieldReader fields(source,
        {"title", "author", "comment", "tempo", "shuffle", "instrumentTrackLock", "padAssignments"});
    song.name = fields.text("title", longestSongName, "New song");
    song.author = fields.text("author", longestAuthor, "");
    song.comment = fields.text("comment", longestComment, "");
    song.tempo = fields.bounded("tempo", song.tempo);
    song.shuffle = fields.bounded("shuffle", song.shuffle);
    if (fields.has("instrumentTrackLock"))
        song.trackLock = fields.flag("instrumentTrackLock", false);
    if (fields.has("padAssignments")) {
        const auto list = fields.list("padAssignments");
        if (list.members().size() != trackCount)
            fields.markRepaired("padAssignments");
        int n = 0;
        for (const auto& member : list.members()) {
            if (++n > trackCount)
                break;
            const double value = member.value.number().value_or(0);
            if (value >= InstrumentNumber::lowest && value <= InstrumentNumber::highest && value == std::round(value))
                song.pads.set(PadNumber{n}, InstrumentNumber{static_cast<int>(value)});
            else
                fields.markRepaired("padAssignments");
        }
    }
    notes.add("The song", fields);
}

void SongReader::readTracks()
{
    // What a track had in version 1 when nobody had touched its fader.
    if (isOld)
        for (int track = 0; track < oldTrackCount; ++track)
            song.tracks[static_cast<std::size_t>(track)].volume = Volume{80};
    const JsonValue list = file.list("tracks");
    if (!list.exists())
        return;
    const int expected = tracksInFile();
    int track = 0;
    for (const JsonMember& member : list.members())
        if (track < expected)
            readTrack(track++, member.value);
    if (list.members().size() != static_cast<std::size_t>(expected))
        notes.addRepair("The tracks", std::to_string(list.members().size()) + " in the file instead of "
                                          + std::to_string(expected));
}

void SongReader::readTrack(int track, JsonValue source)
{
    TrackSettings& settings = song.tracks[static_cast<std::size_t>(track)];
    const std::string part = "Track " + std::to_string(track + 1);
    FieldReader fields(source, {"volume", "mute", "solo", "sends"});
    settings.volume = fields.bounded("volume", settings.volume);
    settings.mute = fields.flag("mute", settings.mute);
    settings.solo = fields.flag("solo", settings.solo);
    if (fields.has("sends"))
        readSends(settings.sends, fields);
    notes.add(part, fields);
}

void SongReader::readSends(Sends& sends, FieldReader& fields)
{
    const JsonValue list = fields.list("sends");
    if (!list.exists())
        return;
    bool isWhole = list.members().size() == sends.size();
    std::size_t place = 0;
    for (const JsonMember& member : list.members()) {
        if (place == sends.size())
            break;
        const double amount = member.value.number().value_or(-1);
        const double allowed = std::clamp<double>(std::round(amount), Volume::lowest, Volume::highest);
        isWhole = isWhole && allowed == amount;
        sends.at(place++) = Volume(static_cast<int>(allowed));
    }
    if (!isWhole)
        fields.markRepaired("sends");
}

/// Without the list, all of them are as in a new song.
void SongReader::readTrackGroups()
{
    if (!file.has("trackGroups"))
        return;
    const JsonValue list = file.list("trackGroups");
    if (!list.exists())
        return;
    std::size_t row = 0;
    for (const JsonMember& member : list.members()) {
        if (row == song.trackGroups.size())
            break;
        const std::size_t first = row * tracksInPattern + 1;
        const std::size_t last = first + tracksInPattern - 1;
        TrackGroupSettings& settings = song.trackGroups[row++];
        const std::string part = "Tracks " + std::to_string(first) + " to " + std::to_string(last);
        FieldReader fields(member.value, {"volume", "mute", "solo", "effects"});
        settings.volume = fields.bounded("volume", settings.volume);
        settings.mute = fields.flag("mute", settings.mute);
        settings.solo = fields.flag("solo", settings.solo);
        if (fields.has("effects"))
            readEffects(settings.effects, fields.list("effects"), part + " FX ");
        notes.add(part, fields);
    }
    if (list.members().size() != song.trackGroups.size())
        file.markRepaired("trackGroups");
}

/// Without the list, the song has the effects of a new one. With it, a place that is not named holds nothing.
void SongReader::readEffects()
{
    if (!file.has("effects"))
        return;
    const JsonValue list = file.list("effects");
    if (!list.exists())
        return;
    song.effects.fill(NoEffect{});
    GoalNames goals;
    readEffects(song.effects, list, "FX ", &goals);
    for (int number = 1; Effect& effect : song.effects) {
        if (!canStandIn(effect, Rack::tracks)) {
            leaveOut("FX " + std::to_string(number), "maximizer");
            effect = NoEffect{};
        }
        ++number;
    }
    readGoals(goals);
}

/// Comes after all effects. What only a later version can play goes to Master, and so does what closes a circle.
void SongReader::readGoals(const GoalNames& names)
{
    for (std::size_t place = 0; place < names.size(); ++place) // First, because an effect only goes into one on Send.
        song.effectsTurnedAround[place] = names[place] && !std::holds_alternative<NoEffect>(song.effects[place])
            && (*names[place] == insertName) == isUsuallyOnSend(song.effects[place]);
    for (std::size_t place = 0; place < names.size(); ++place) {
        const int number = static_cast<int>(place);
        if (!names[place] || (*names[place] == insertName && !isOnSend(song, number)))
            continue;
        const auto goal = goalNamed(*names[place]);
        if (goal && canGoTo(song, number, *goal))
            song.effectGoals[place] = *goal;
        else
            leaveOut("FX " + std::to_string(number + 1), goesToField);
    }
}

/// `rack` stands before the number of the place in a message. `goals` gets the names that stand there. Without it, the
/// rack has no goals.
void SongReader::readEffects(std::span<Effect> effects, JsonValue list, const std::string& rack, GoalNames* goals)
{
    std::set<int> found;
    int leftOut = 0;
    for (const JsonMember& member : list.members()) {
        FieldReader fields(member.value, {"place", "kind", "on", "settings", goesToField});
        const auto place = fields.exact("place", 1, static_cast<int>(effects.size()));
        if (!place || !found.insert(*place).second) {
            ++leftOut;
            continue;
        }
        const std::string part = rack + std::to_string(*place);
        effects[static_cast<std::size_t>(*place - 1)] = readEffect(part, fields);
        if (fields.has(goesToField) && goals)
            goals->at(static_cast<std::size_t>(*place - 1)) = fields.any(goesToField).text().value_or("");
        else if (fields.has(goesToField))
            leaveOut(part, goesToField);
        notes.add(part, fields);
    }
    notes.addLeftOut(leftOut, "effect without a valid place of its own", "effects without a valid place of their own");
}

Effect SongReader::readEffect(const std::string& part, FieldReader& fields)
{
    const auto withSwitch = [&](auto effect) -> Effect {
        if (fields.has("on"))
            effect.isOn = fields.flag("on", true);
        return effect;
    };
    const JsonValue kind = fields.any("kind");
    if (kind.text() == "delay")
        return withSwitch(readDelay(part, fields.object("settings")));
    if (kind.text() == "reverb")
        return withSwitch(readReverb(part, fields.object("settings")));
    if (kind.text() == "filter")
        return withSwitch(readFilter(part, fields.object("settings")));
    if (kind.text() == "compressor")
        return withSwitch(readCompressor(part, fields.object("settings")));
    if (kind.text() == "eq")
        return withSwitch(readEq(part, fields.object("settings")));
    if (kind.text() == "tube_drive")
        return withSwitch(readTubeDrive(part, fields.object("settings")));
    if (kind.text() == "pumper")
        return withSwitch(readPumper(part, fields.object("settings")));
    if (kind.text() == "stutter")
        return withSwitch(readStutter(part, fields.object("settings")));
    if (kind.text() == "gate")
        return withSwitch(readGate(part, fields.object("settings")));
    if (kind.text() == "tremolo")
        return withSwitch(readTremolo(part, fields.object("settings")));
    if (kind.text() == "amp")
        return withSwitch(readAmp(part, fields.object("settings")));
    if (kind.text() == "fuzz")
        return withSwitch(readFuzz(part, fields.object("settings")));
    if (kind.text() == "tiny_speaker")
        return withSwitch(readTinySpeaker(part, fields.object("settings")));
    if (kind.text() == "crusher")
        return withSwitch(readCrusher(part, fields.object("settings")));
    if (kind.text() == "vinyl")
        return withSwitch(readVinyl(part, fields.object("settings")));
    if (kind.text() == "distortion")
        return withSwitch(readDistortion(part, fields.object("settings")));
    if (kind.text() == "ring_mod")
        return withSwitch(readRingMod(part, fields.object("settings")));
    if (kind.text() == "chorus")
        return withSwitch(readChorus(part, fields.object("settings")));
    if (kind.text() == "flanger")
        return withSwitch(readFlanger(part, fields.object("settings")));
    if (kind.text() == "maximizer")
        return withSwitch(readMaximizer(part, fields.object("settings")));
    if (const auto laterKind = kind.text())
        leaveOut(part, *laterKind);
    else if (kind.exists())
        fields.markRepaired("kind");
    return NoEffect{};
}

/// It is one of a later version, or it stands where only a later version can have it.
void SongReader::leaveOut(const std::string& part, std::string_view kind)
{
    NameList unknown;
    unknown.add(kind);
    notes.addUnknown(part, unknown);
}

Delay SongReader::readDelay(const std::string& part, JsonValue source)
{
    Delay delay;
    if (!source.exists())
        return delay;
    FieldReader fields(source, {"left", "right", "repeats", "high_cut", "volume", "duck", "ping_pong", "tape"});
    delay.left = readSteps(fields, "left", delay.left);
    delay.right = readSteps(fields, "right", delay.right);
    delay.repeats = fields.bounded("repeats", delay.repeats);
    delay.highCut = fields.bounded("high_cut", delay.highCut);
    delay.volume = fields.bounded("volume", delay.volume);
    if (fields.has("duck")) // A file leaves out 0%.
        delay.duck = fields.bounded("duck", delay.duck);
    if (fields.has("ping_pong"))
        delay.pingPong = fields.flag("ping_pong", delay.pingPong);
    if (fields.has("tape"))
        delay.tape = fields.bounded("tape", delay.tape);
    notes.add(part, fields);
    return delay;
}

Reverb SongReader::readReverb(const std::string& part, JsonValue source)
{
    Reverb reverb;
    if (!source.exists())
        return reverb;
    FieldReader fields(
        source, {"length_ms", "gap_sync", "gap_ms", "gap_steps", "low_cut", "high_cut", "volume", "duck", "shimmer"});
    reverb.length = fields.bounded("length_ms", reverb.length);
    reverb.gapSync = fields.flag("gap_sync", reverb.gapSync);
    reverb.gap = fields.bounded("gap_ms", reverb.gap);
    reverb.gapSteps = readParts(fields, "gap_steps", reverb.gapSteps, 10);
    reverb.lowCut = fields.bounded("low_cut", reverb.lowCut);
    reverb.highCut = fields.bounded("high_cut", reverb.highCut);
    reverb.volume = fields.bounded("volume", reverb.volume);
    if (fields.has("duck"))
        reverb.duck = fields.bounded("duck", reverb.duck);
    if (fields.has("shimmer"))
        reverb.shimmer = fields.bounded("shimmer", reverb.shimmer);
    notes.add(part, fields);
    return reverb;
}

TrackFilter SongReader::readFilter(const std::string& part, JsonValue source)
{
    using Type = TrackFilter::Type;
    using Shape = TrackFilter::Shape;
    TrackFilter filter;
    if (!source.exists())
        return filter;
    FieldReader fields(source,
        {"type", "cutoff", "resonance", "gain", "slope", "wobble", "shape", "sync", "speed_steps", "speed_hz", "follow",
            "sidechain", "mix"});
    filter.type = readChoice(fields, "type", {Type::low, Type::band, Type::high}, filter.type);
    filter.cutoff = fields.bounded("cutoff", filter.cutoff);
    filter.resonance = fields.bounded("resonance", filter.resonance);
    if (fields.has("gain")) // A file leaves out 0 dB.
        filter.gain = readParts(fields, "gain", filter.gain, 2);
    filter.slope = readSlope(fields, {TrackFilter::Slope::of12, TrackFilter::Slope::of24});
    // And all that follows, where it is as in a new filter.
    if (fields.has("wobble"))
        filter.wobble = fields.bounded("wobble", filter.wobble);
    if (fields.has("shape"))
        filter.shape = readChoice(
            fields, "shape", {Shape::sine, Shape::ramp, Shape::square, Shape::random}, filter.shape);
    if (fields.has("sync"))
        filter.sync = fields.flag("sync", filter.sync);
    if (fields.has("speed_steps"))
        filter.steps = readSteps(fields, "speed_steps", filter.steps);
    if (fields.has("speed_hz"))
        filter.speed = readParts(fields, "speed_hz", filter.speed, 100);
    if (fields.has("follow"))
        filter.follow = fields.bounded("follow", filter.follow);
    if (fields.has("sidechain"))
        filter.sidechain = fields.bounded("sidechain", filter.sidechain);
    if (fields.has("mix"))
        filter.mix = fields.bounded("mix", filter.mix);
    notes.add(part, fields);
    return filter;
}

Compressor SongReader::readCompressor(const std::string& part, JsonValue source)
{
    Compressor compressor;
    if (!source.exists())
        return compressor;
    FieldReader fields(source,
        {"threshold", "ratio", "attack_ms", "release_ms", "gain", "mix", "sidechain", "bass_cut", "auto_gain"});
    compressor.threshold = fields.bounded("threshold", compressor.threshold);
    compressor.ratio = readParts(fields, "ratio", compressor.ratio, 2);
    compressor.attack = fields.bounded("attack_ms", compressor.attack);
    compressor.release = fields.bounded("release_ms", compressor.release);
    compressor.gain = readParts(fields, "gain", compressor.gain, 2);
    if (fields.has("mix")) // A file leaves out 100%, and also a Sidechain, Bass cut or Auto Gain that is off.
        compressor.mix = fields.bounded("mix", compressor.mix);
    if (fields.has("sidechain"))
        compressor.sidechain = fields.bounded("sidechain", compressor.sidechain);
    if (const auto hertz = fields.has("bass_cut")
            ? fields.nearest("bass_cut", CompressorBassCut::lowest, CompressorBassCut::highest)
            : std::nullopt)
        compressor.bassCut = CompressorBassCut{*hertz};
    if (fields.has("auto_gain"))
        compressor.autoGain = fields.flag("auto_gain", compressor.autoGain);
    notes.add(part, fields);
    return compressor;
}

/// A band that is not in the list stays as in a new EQ.
Eq SongReader::readEq(const std::string& part, JsonValue source)
{
    Eq eq;
    if (!source.exists())
        return eq;
    FieldReader fields(source, {"bands", "mix"});
    if (const JsonValue list = fields.list("bands"); list.exists()) {
        if (list.members().size() != eq.bands.size())
            fields.markRepaired("bands");
        std::size_t number = 0;
        for (const JsonMember& member : list.members()) {
            if (number == eq.bands.size())
                break;
            readEqBand(eq.bands[number], number, part + ", band " + std::to_string(number + 1), member.value);
            ++number;
        }
    }
    if (fields.has("mix"))
        eq.mix = fields.bounded("mix", eq.mix);
    notes.add(part, fields);
    return eq;
}

/// `number` counts from 0.
void SongReader::readEqBand(EqBand& band, std::size_t number, const std::string& part, JsonValue source)
{
    using Slope = EqBand::Slope;
    FieldReader fields(source, {"type", "frequency", "gain", "q", "slope", "shift", "part", "threshold"});
    const JsonValue name = fields.any("type");
    const auto type = typeFromFile(name.text().value_or(""), number);
    if (name.exists() && !type)
        fields.markRepaired("type");
    band.type = type.value_or(band.type);
    band.frequency = fields.bounded("frequency", band.frequency);
    band.gain = readParts(fields, "gain", band.gain, 2);
    band.q = readParts(fields, "q", band.q, 10);
    band.slope = readSlope(fields, {Slope::of12, Slope::of24, Slope::of36, Slope::of48});
    if (fields.has("shift"))
        band.shift = fields.bounded("shift", band.shift);
    if (fields.has("part"))
        band.part = readPart(fields);
    if (const auto decibels = fields.has("threshold")
            ? fields.nearest("threshold", EqThreshold::lowest, EqThreshold::highest)
            : std::nullopt)
        band.threshold = EqThreshold{*decibels};
    notes.add(part, fields);
}

TubeDrive SongReader::readTubeDrive(const std::string& part, JsonValue source)
{
    using Mode = TubeDrive::Mode;
    TubeDrive drive;
    if (!source.exists())
        return drive;
    FieldReader fields(source, {"drive", "tone", "clean_bass", "volume", "mode", "mix"});
    drive.drive = fields.bounded("drive", drive.drive);
    drive.tone = fields.bounded("tone", drive.tone);
    if (const auto hertz = fields.has("clean_bass") // A file leaves it out when it is off.
            ? fields.nearest("clean_bass", TubeDriveBass::lowest, TubeDriveBass::highest)
            : std::nullopt)
        drive.cleanBass = TubeDriveBass{*hertz};
    drive.volume = readParts(fields, "volume", drive.volume, 2);
    if (fields.has("mode"))
        drive.mode = readChoice(fields, "mode", {Mode::tube, Mode::tape, Mode::transistor}, drive.mode);
    if (fields.has("mix"))
        drive.mix = fields.bounded("mix", drive.mix);
    notes.add(part, fields);
    return drive;
}

Pumper SongReader::readPumper(const std::string& part, JsonValue source)
{
    Pumper pumper;
    if (!source.exists())
        return pumper;
    FieldReader fields(source,
        {"sync", "speed_steps", "speed_hz", "depth", "attack", "hold", "release", "shape", "shift", "sidechain",
            "bass_only", "mix", "custom_curve"});
    pumper.sync = fields.flag("sync", pumper.sync);
    pumper.steps = readSteps(fields, "speed_steps", pumper.steps);
    pumper.speed = readParts(fields, "speed_hz", pumper.speed, 10);
    pumper.depth = fields.bounded("depth", pumper.depth);
    pumper.attack = fields.bounded("attack", pumper.attack);
    pumper.hold = fields.bounded("hold", pumper.hold);
    pumper.release = fields.bounded("release", pumper.release);
    pumper.shape = fields.bounded("shape", pumper.shape);
    pumper.shift = fields.bounded("shift", pumper.shift);
    if (fields.has("sidechain")) // A file leaves it out when it is off.
        pumper.sidechain = fields.bounded("sidechain", pumper.sidechain);
    if (const auto hertz = fields.has("bass_only")
            ? fields.nearest("bass_only", PumperBass::lowest, PumperBass::highest)
            : std::nullopt)
        pumper.bassOnly = PumperBass{*hertz};
    if (fields.has("custom_curve")) {
        if (const JsonValue list = fields.list("custom_curve"); list.exists()) {
            std::array<PumperCurvePoint, pumperCurveMaxPoints> raw{};
            std::size_t count = 0;
            bool isRight = true;
            for (const JsonMember& member : list.members()) {
                if (count == pumperCurveMaxPoints) {
                    isRight = false;
                    break;
                }
                if (!member.value.isObject()) {
                    isRight = false;
                    continue;
                }
                FieldReader pointFields(member.value, {"x", "y"});
                const auto x = pointFields.nearest("x", PumperCurveX::lowest, PumperCurveX::highest);
                const auto y = pointFields.nearest("y", PumperCurveY::lowest, PumperCurveY::highest);
                if (!x || !y) {
                    isRight = false;
                    continue;
                }
                if (!pointFields.clean())
                    isRight = false;
                if (count > 0 && *x < raw[count - 1].x.value())
                    isRight = false;
                raw[count++] = {PumperCurveX{*x}, PumperCurveY{*y}};
            }
            if (count >= pumperCurveMinPoints) {
                pumper.customCurve = pumperCurveFrom(std::span<const PumperCurvePoint>(raw).first(count));
            } else {
                isRight = false;
            }
            if (!isRight)
                fields.markRepaired("custom_curve");
        }
    }
    if (fields.has("mix"))
        pumper.mix = fields.bounded("mix", pumper.mix);
    notes.add(part, fields);
    return pumper;
}

Stutter SongReader::readStutter(const std::string& part, JsonValue source)
{
    Stutter s;
    if (!source.exists())
        return s;
    FieldReader fields(source, {"length", "every", "chance", "pitch", "fade", "slow_down", "reverse", "chop", "mix"});
    s.length = fields.bounded("length", s.length);
    s.every = fields.bounded("every", s.every);
    s.chance = fields.bounded("chance", s.chance);
    s.pitch = fields.bounded("pitch", s.pitch);
    s.fade = fields.bounded("fade", s.fade);
    s.slowDown = fields.bounded("slow_down", s.slowDown);
    s.reverse = fields.flag("reverse", s.reverse);
    s.chop = fields.flag("chop", s.chop);
    if (fields.has("mix"))
        s.mix = fields.bounded("mix", s.mix);
    notes.add(part, fields);
    return s;
}

Gate SongReader::readGate(const std::string& part, JsonValue source)
{
    Gate gate;
    if (!source.exists())
        return gate;
    FieldReader fields(source, {"threshold", "attack_ms", "hold_ms", "release_ms", "range", "sidechain", "mix"});
    gate.threshold = fields.bounded("threshold", gate.threshold);
    gate.attack = fields.bounded("attack_ms", gate.attack);
    gate.hold = fields.bounded("hold_ms", gate.hold);
    gate.release = fields.bounded("release_ms", gate.release);
    if (fields.has("range")) // A file leaves it out when it is Full, and the next one when it is off.
        gate.range = fields.bounded("range", gate.range);
    if (fields.has("sidechain"))
        gate.sidechain = fields.bounded("sidechain", gate.sidechain);
    if (fields.has("mix"))
        gate.mix = fields.bounded("mix", gate.mix);
    notes.add(part, fields);
    return gate;
}

Tremolo SongReader::readTremolo(const std::string& part, JsonValue source)
{
    Tremolo tremolo;
    if (!source.exists())
        return tremolo;
    FieldReader fields(source,
        {"sync", "speed_steps", "speed_hz", "depth", "shape", "stereo", "mix", "steps", "pattern_length",
            "step_levels"});
    tremolo.sync = fields.flag("sync", tremolo.sync);
    tremolo.steps = readSteps(fields, "speed_steps", tremolo.steps);
    tremolo.speed = readParts(fields, "speed_hz", tremolo.speed, 10);
    tremolo.depth = fields.bounded("depth", tremolo.depth);
    tremolo.shape = fields.bounded("shape", tremolo.shape);
    tremolo.stereo = fields.bounded("stereo", tremolo.stereo);
    if (fields.has("steps"))
        tremolo.useSteps = fields.flag("steps", tremolo.useSteps);
    if (fields.has("pattern_length")) {
        const auto count = fields.exact("pattern_length", 4, 16);
        const auto length = count ? tremoloPatternLengthFrom(*count) : std::nullopt;
        if (length)
            tremolo.patternLength = *length;
        else
            fields.markRepaired("pattern_length");
    }
    if (fields.has("step_levels")) {
        if (const JsonValue list = fields.list("step_levels"); list.exists()) {
            std::size_t index = 0;
            bool isRight = true;
            for (const JsonMember& member : list.members()) {
                if (index == tremoloStepCount) {
                    isRight = false;
                    ++index;
                    break;
                }
                if (const auto number = member.value.number()) {
                    const double rounded = std::clamp(std::round(*number),
                        static_cast<double>(TremoloStepLevel::lowest),
                        static_cast<double>(TremoloStepLevel::highest));
                    isRight = isRight && rounded == *number;
                    tremolo.stepLevels[index] = TremoloStepLevel{static_cast<int>(rounded)};
                } else {
                    isRight = false;
                }
                ++index;
            }
            if (!isRight || index != tremoloStepCount)
                fields.markRepaired("step_levels");
        }
    }
    if (fields.has("mix"))
        tremolo.mix = fields.bounded("mix", tremolo.mix);
    notes.add(part, fields);
    return tremolo;
}

Amp SongReader::readAmp(const std::string& part, JsonValue source)
{
    using Model = Amp::Model;
    using Box = Amp::Box;
    using Mic = Amp::Mic;
    Amp amp;
    if (!source.exists())
        return amp;
    FieldReader fields(source, {"gain", "bass", "mid", "treble", "volume", "sweet_spot", "model", "box", "mic", "mix"});
    amp.gain = fields.bounded("gain", amp.gain);
    amp.bass = fields.bounded("bass", amp.bass);
    amp.mid = fields.bounded("mid", amp.mid);
    amp.treble = fields.bounded("treble", amp.treble);
    amp.volume = readParts(fields, "volume", amp.volume, 2);
    if (fields.has("sweet_spot")) // A file leaves it out where it is at the start.
        amp.sweetSpot = fields.bounded("sweet_spot", amp.sweetSpot);
    if (fields.has("model"))
        amp.model = readChoice(fields, "model",
            {Model::britishCrunch, Model::acoustic, Model::metal, Model::bass, Model::tinyRadio,
                Model::americanClean, Model::americanTweed, Model::britishChime},
            amp.model);
    if (fields.has("box"))
        amp.box = readChoice(fields, "box", {Box::standard, Box::smallBox, Box::open, Box::wall, Box::direct}, amp.box);
    if (fields.has("mic"))
        amp.mic = readChoice(
            fields, "mic", {Mic::nearCenter, Mic::nearRim, Mic::farCenter, Mic::farRim}, amp.mic);
    if (fields.has("mix"))
        amp.mix = fields.bounded("mix", amp.mix);
    notes.add(part, fields);
    return amp;
}

Fuzz SongReader::readFuzz(const std::string& part, JsonValue source)
{
    Fuzz fuzz;
    if (!source.exists())
        return fuzz;
    FieldReader fields(source, {"drive", "fuzz", "octave", "starve", "tone", "volume", "mix"});
    fuzz.drive = fields.bounded("drive", fuzz.drive);
    fuzz.fuzz = fields.bounded("fuzz", fuzz.fuzz);
    if (fields.has("octave")) // A file leaves these two out when they are 0.
        fuzz.octave = fields.bounded("octave", fuzz.octave);
    if (fields.has("starve"))
        fuzz.starve = fields.bounded("starve", fuzz.starve);
    fuzz.tone = fields.bounded("tone", fuzz.tone);
    fuzz.volume = readParts(fields, "volume", fuzz.volume, 2);
    if (fields.has("mix"))
        fuzz.mix = fields.bounded("mix", fuzz.mix);
    notes.add(part, fields);
    return fuzz;
}

TinySpeaker SongReader::readTinySpeaker(const std::string& part, JsonValue source)
{
    TinySpeaker pedal;
    if (!source.exists())
        return pedal;
    FieldReader fields(source, {"speaker", "size", "dirt", "battery", "noise", "volume", "mix"});
    using Speaker = TinySpeaker::Speaker;
    pedal.speaker = readChoice(fields, "speaker",
        {Speaker::phone, Speaker::pocketRadio, Speaker::toy, Speaker::oldTv, Speaker::megaphone}, pedal.speaker);
    pedal.size = fields.bounded("size", pedal.size);
    pedal.dirt = fields.bounded("dirt", pedal.dirt);
    pedal.battery = fields.bounded("battery", pedal.battery);
    pedal.noise = fields.bounded("noise", pedal.noise);
    pedal.volume = readParts(fields, "volume", pedal.volume, 10);
    if (fields.has("mix"))
        pedal.mix = fields.bounded("mix", pedal.mix);
    notes.add(part, fields);
    return pedal;
}

Crusher SongReader::readCrusher(const std::string& part, JsonValue source)
{
    Crusher crusher;
    if (!source.exists())
        return crusher;
    FieldReader fields(source, {"bits", "rate_hz", "jitter", "tone", "clean_bass", "volume", "mix"});
    crusher.bits = fields.bounded("bits", crusher.bits);
    crusher.rate = fields.bounded("rate_hz", crusher.rate);
    crusher.jitter = fields.bounded("jitter", crusher.jitter);
    crusher.tone = fields.bounded("tone", crusher.tone);
    if (const auto hertz = fields.has("clean_bass") // A file leaves it out when it is off.
            ? fields.nearest("clean_bass", CrusherBass::lowest, CrusherBass::highest)
            : std::nullopt)
        crusher.cleanBass = CrusherBass{*hertz};
    crusher.volume = readParts(fields, "volume", crusher.volume, 2);
    if (fields.has("mix"))
        crusher.mix = fields.bounded("mix", crusher.mix);
    notes.add(part, fields);
    return crusher;
}

Vinyl SongReader::readVinyl(const std::string& part, JsonValue source)
{
    Vinyl vinyl;
    if (!source.exists())
        return vinyl;
    FieldReader fields(source, {"year", "wear", "crackle", "warp", "noise", "mix", "stop"});
    vinyl.year = fields.bounded("year", vinyl.year);
    vinyl.wear = fields.bounded("wear", vinyl.wear);
    vinyl.crackle = fields.bounded("crackle", vinyl.crackle);
    vinyl.warp = fields.bounded("warp", vinyl.warp);
    vinyl.noise = fields.bounded("noise", vinyl.noise);
    vinyl.mix = fields.bounded("mix", vinyl.mix);
    vinyl.stop = fields.flag("stop", vinyl.stop);
    notes.add(part, fields);
    return vinyl;
}

Distortion SongReader::readDistortion(const std::string& part, JsonValue source)
{
    Distortion distortion;
    if (!source.exists())
        return distortion;
    FieldReader fields(source,
        {"gain", "bass", "treble", "scoop", "sweet_spot", "volume", "magic", "ball", "sync", "speed_steps",
            "speed_hz", "mix"});
    distortion.gain = fields.bounded("gain", distortion.gain);
    distortion.bass = fields.bounded("bass", distortion.bass);
    distortion.treble = fields.bounded("treble", distortion.treble);
    distortion.scoop = fields.bounded("scoop", distortion.scoop);
    distortion.sweetSpot = fields.bounded("sweet_spot", distortion.sweetSpot);
    distortion.volume = readParts(fields, "volume", distortion.volume, 2);
    distortion.magic = fields.bounded("magic", distortion.magic);
    const JsonValue ball = fields.any("ball");
    if (ball.text() == "roll")
        distortion.ball = Distortion::Ball::roll;
    else if (ball.text() == "shoot")
        distortion.ball = Distortion::Ball::shoot;
    else if (ball.exists())
        fields.markRepaired("ball");
    distortion.sync = fields.flag("sync", distortion.sync);
    distortion.steps = readSteps(fields, "speed_steps", distortion.steps);
    distortion.speed = readParts(fields, "speed_hz", distortion.speed, 10);
    if (fields.has("mix"))
        distortion.mix = fields.bounded("mix", distortion.mix);
    notes.add(part, fields);
    return distortion;
}

RingMod SongReader::readRingMod(const std::string& part, JsonValue source)
{
    RingMod ringMod;
    if (!source.exists())
        return ringMod;
    FieldReader fields(source,
        {"frequency_hz", "transpose", "wave", "direction", "wobble", "sync", "speed_steps", "speed_hz",
            "follow_notes", "mix"});
    ringMod.frequency = fields.bounded("frequency_hz", ringMod.frequency);
    ringMod.transpose = fields.bounded("transpose", ringMod.transpose);
    ringMod.wave = fields.bounded("wave", ringMod.wave);
    const JsonValue direction = fields.any("direction");
    if (direction.text() == "both")
        ringMod.direction = RingMod::Direction::both;
    else if (direction.text() == "up")
        ringMod.direction = RingMod::Direction::up;
    else if (direction.text() == "down")
        ringMod.direction = RingMod::Direction::down;
    else if (direction.exists())
        fields.markRepaired("direction");
    ringMod.wobble = fields.bounded("wobble", ringMod.wobble);
    ringMod.sync = fields.flag("sync", ringMod.sync);
    ringMod.steps = readSteps(fields, "speed_steps", ringMod.steps);
    ringMod.speed = readParts(fields, "speed_hz", ringMod.speed, 100);
    ringMod.followNotes = fields.flag("follow_notes", ringMod.followNotes);
    ringMod.mix = fields.bounded("mix", ringMod.mix);
    notes.add(part, fields);
    return ringMod;
}

Chorus SongReader::readChorus(const std::string& part, JsonValue source)
{
    Chorus chorus;
    if (!source.exists())
        return chorus;
    FieldReader fields(
        source, {"sync", "speed_steps", "speed_hz", "depth", "voices", "stereo", "clean_bass", "warm", "mix"});
    chorus.sync = fields.flag("sync", chorus.sync);
    chorus.steps = readSteps(fields, "speed_steps", chorus.steps);
    chorus.speed = readParts(fields, "speed_hz", chorus.speed, 100);
    chorus.depth = fields.bounded("depth", chorus.depth);
    chorus.voices = fields.bounded("voices", chorus.voices);
    chorus.stereo = fields.bounded("stereo", chorus.stereo);
    if (const auto hertz = fields.has("clean_bass") // A file leaves it out when it is off.
            ? fields.nearest("clean_bass", ChorusBass::lowest, ChorusBass::highest)
            : std::nullopt)
        chorus.cleanBass = ChorusBass{*hertz};
    chorus.warm = fields.flag("warm", chorus.warm);
    chorus.mix = fields.bounded("mix", chorus.mix);
    notes.add(part, fields);
    return chorus;
}

Flanger SongReader::readFlanger(const std::string& part, JsonValue source)
{
    Flanger flanger;
    if (!source.exists())
        return flanger;
    FieldReader fields(source,
        {"sync", "speed_steps", "speed_hz", "depth", "delay_ms", "feedback", "stereo", "mix", "through_zero"});
    flanger.sync = fields.flag("sync", flanger.sync);
    flanger.steps = readSteps(fields, "speed_steps", flanger.steps);
    flanger.speed = readParts(fields, "speed_hz", flanger.speed, 100);
    flanger.depth = fields.bounded("depth", flanger.depth);
    flanger.delay = readParts(fields, "delay_ms", flanger.delay, 10);
    flanger.feedback = fields.bounded("feedback", flanger.feedback);
    flanger.stereo = fields.bounded("stereo", flanger.stereo);
    flanger.mix = fields.bounded("mix", flanger.mix);
    flanger.throughZero = fields.flag("through_zero", flanger.throughZero);
    notes.add(part, fields);
    return flanger;
}

Maximizer SongReader::readMaximizer(const std::string& part, JsonValue source)
{
    Maximizer maximizer;
    if (!source.exists())
        return maximizer;
    FieldReader fields(source, {"loudness", "ceiling", "release_ms"});
    maximizer.loudness = readParts(fields, "loudness", maximizer.loudness, 2);
    maximizer.ceiling = readParts(fields, "ceiling", maximizer.ceiling, 2);
    maximizer.release = fields.bounded("release_ms", maximizer.release);
    notes.add(part, fields);
    return maximizer;
}

void SongReader::readMaster()
{
    const JsonValue source = file.object("master");
    if (!source.exists())
        return;
    FieldReader fields(source, {"volume", "effects"});
    song.masterVolume = fields.bounded("volume", song.masterVolume);
    if (fields.has("effects"))
        readEffects(song.masterEffects, fields.list("effects"), "Master FX ");
    notes.add("The master", fields);
}

/// Whether every sound is within the limit for unknown settings.
bool SongReader::readInstruments()
{
    const JsonValue list = file.list("instruments");
    std::map<int, Instrument> found;
    int leftOut = 0;
    for (const JsonMember& member : list.members()) {
        FieldReader fields(member.value, {"number", "colour", "from", "name", "drum", "synthVersion", "settings"});
        const auto number = fields.exact("number", InstrumentNumber::lowest, InstrumentNumber::highest);
        if (!number || found.contains(*number)) {
            ++leftOut;
            continue;
        }
        const std::string part = "Instrument " + std::to_string(*number);
        auto sound = readSound(fields, part, part, rules, notes);
        if (!sound)
            return false;
        sound->colour = fields.colour("colour");
        auto& origin = song.origins.value.emplace_back(readOrigin(part, fields));
        origin.sound = sound->sound;
        origin.origin = sound->origin;
        found.emplace(*number, std::move(*sound));
        notes.add(part, fields);
    }
    notes.addLeftOut(leftOut, "instrument without a valid number of its own",
                     "instruments without a valid number of their own");
    fillInstruments(std::move(found), !list.exists());
    // The app writes the field for one instrument or more, or for none at all.
    if (std::ranges::all_of(song.origins.value,
                            [](const SoundOrigin& origin) { return origin.place == SoundOrigin::Place::none; }))
        song.origins.value.clear();
    return true;
}

/// A wrong one is unknown, so that nothing is ever written over a sound because of it.
SoundOrigin SongReader::readOrigin(const std::string& part, FieldReader& fields)
{
    SoundOrigin origin{.place = SoundOrigin::Place::none};
    if (!fields.has("from"))
        return origin;
    origin.place = SoundOrigin::Place::unknown;
    const JsonValue source = fields.object("from");
    if (!source.exists())
        return origin;
    FieldReader from(source, {"place", "name", "state"});
    if (from.has("place") || from.has("name")) {
        const auto place = from.any("place").text();
        const std::string name = from.text("name", longestInstrumentName, "");
        for (const auto kept : {SoundOrigin::Place::own, SoundOrigin::Place::song})
            if (place == nameInFile(kept) && !name.empty())
                origin = {.place = kept, .name = name};
        if (origin.isKept() && from.has("state")) // Most songs have none, and that is nothing to repair.
            origin.state = from.text("state", longestSoundState, "");
        if (!origin.isKept())
            from.markRepaired("place");
    }
    notes.add(part + ", its kept sound", from);
    return origin;
}

/// Puts the instruments in a row. A gap gets the starting sound, and so does a song without any instrument. In
/// Instrument Track Lock Mode, each track needs one.
void SongReader::fillInstruments(std::map<int, Instrument> found, bool listMissing)
{
    const int highest = std::max(song.trackLock ? trackCount : 1, found.empty() ? 1 : found.rbegin()->first);
    for (int number = 1; number <= highest; ++number) {
        if (const auto instrument = found.find(number); instrument != found.end()) {
            song.instruments.push_back(std::move(instrument->second));
            continue;
        }
        const std::string name = "Instrument " + std::to_string(number);
        Instrument startingSound;
        startingSound.name = name;
        startingSound.synthVersion = rules.newestSynth;
        song.instruments.push_back(std::move(startingSound));
        if (!listMissing)
            notes.addRepair(name, "missing, and now has the starting sound");
    }
}

/// The same for the saved sounds. A name is to them what a number is to an instrument.
bool SongReader::readSavedSounds()
{
    if (!file.has("savedSounds"))
        return true;
    std::set<std::string> names;
    int leftOut = 0;
    int tooMany = 0;
    for (const JsonMember& member : file.list("savedSounds").members()) {
        if (song.savedSounds.size() >= mostSavedSounds) {
            ++tooMany;
            continue;
        }
        FieldReader fields(member.value, {"name", "drum", "synthVersion", "settings"});
        const auto text = fields.any("name").text();
        const std::string name(firstCharacters(text.value_or(""), longestInstrumentName));
        if (!text || !names.insert(name).second) {
            ++leftOut;
            continue;
        }
        const std::string part = "Saved sound \"" + name + '"';
        auto sound = readSound(fields, part, name, rules, notes);
        if (!sound)
            return false;
        song.savedSounds.push_back(std::move(*sound));
        notes.add(part, fields);
    }
    notes.addLeftOut(leftOut, "saved sound without a name of its own", "saved sounds without a name of their own");
    const std::string limit = " after the first " + std::to_string(mostSavedSounds);
    notes.addLeftOut(tooMany, "saved sound" + limit, "saved sounds" + limit);
    return true;
}

/// Whether the automation is within the limit for what this app does not know.
bool SongReader::readPatterns(JsonValue list)
{
    std::map<int, ReadTracks> found;
    std::map<int, OwnColour> colours;
    std::map<int, Automation> automation;
    int leftOut = 0;
    for (const JsonMember& member : list.members()) {
        FieldReader fields = isOld ? FieldReader(member.value, {"number", "colour", "cells"})
                                   : FieldReader(member.value, {"number", "colour", "cells", "automation"});
        const auto number = fields.exact("number", 0, highestNumber());
        if (!number || found.contains(*number)) {
            ++leftOut;
            continue;
        }
        if (const auto colour = fields.colour("colour"))
            colours.emplace(*number, *colour);
        if (!isOld && fields.has("automation")
            && !readAutomation(patternName(*number), fields.list("automation"), automation[*number]))
            return false;
        found.emplace(*number, readPattern(*number, fields));
    }
    notes.addLeftOut(leftOut, "pattern without a valid number of its own",
                     "patterns without a valid number of their own");
    const std::string limit = " after the first " + std::to_string(mostAutomationNotes);
    notes.addLeftOut(automationNotesLeftOut, "automation note" + limit, "automation notes" + limit);
    const std::string most = " above the limit for automation";
    notes.addLeftOut(changesLeftOut, "change" + most, "changes" + most);
    if (isOld) {
        std::erase_if(found, [this](const auto& pattern) {
            return pattern.second == ReadTracks{} && std::ranges::find(oldOrder, pattern.first) == oldOrder.end();
        });
        takeOldPatterns(song, std::move(found), oldOrder);
        return true;
    }
    for (const auto& [number, tracks] : found) {
        Pattern& pattern = song.patterns.emplace_back();
        pattern.id = patternWithNumber(number);
        std::ranges::copy_n(tracks.begin(), tracksInPattern, pattern.slots.begin());
        if (const auto colour = colours.find(number); colour != colours.end())
            pattern.colour = colour->second;
        if (const auto back = automation.find(number); back != automation.end())
            pattern.automation = std::move(back->second);
    }
    return true;
}

/// Whether what this app does not know is within the limit.
bool SongReader::readAutomation(const std::string& part, JsonValue list, Automation& automation)
{
    NameList unknown;
    NameList newer;
    int leftOut = 0;
    for (const JsonMember& member : list.members()) {
        if (automationNotes >= mostAutomationNotes) {
            ++automationNotesLeftOut;
            continue;
        }
        FieldReader fields(member.value, {"track", "step", "glide", "changes"});
        const auto track = fields.exact("track", 1, tracksInPattern);
        const auto step = fields.exact("step", 1, stepCount);
        if (!track || !step || automation.contains({*track - 1, *step - 1})) {
            ++leftOut;
            continue;
        }
        ++automationNotes;
        AutomationNote& note = automation[{*track - 1, *step - 1}];
        note.glide = fields.flag("glide", false);
        const std::string place = part + ", automation on track " + std::to_string(*track) + ", step "
            + std::to_string(*step);
        if (!readChanges(place, fields.object("changes"), note.changes, newer))
            return false;
        unknown.addNew(fields.takeUnknown());
        if (!fields.clean())
            notes.add(place, fields);
    }
    // One line for the whole pattern, because a newer app may have added something to every note.
    if (!newer.empty())
        notes.addNewer(part, newer);
    notes.addUnknown(part, unknown);
    notes.addLeftOut(leftOut, "automation note of " + part, "automation notes of " + part);
    return true;
}

bool SongReader::readChanges(const std::string& part, JsonValue source, ControlChanges& found, NameList& newer)
{
    NameList repaired;
    for (const JsonMember& member : source.members()) {
        if (changes >= mostAutomationChanges || found.size() >= mostChangesInNote) {
            ++changesLeftOut;
            continue;
        }
        const std::size_t room = mostUnknownAutomationBytes - unknownAutomationBytes;
        const SettingRule* rule = ruleForControl(member.name, rules);
        auto value = valueOfChange(member.value, rule, room);
        if (!value || (!rule && member.name.size() > room))
            return false;
        std::string control(member.name);
        if (auto* word = std::get_if<std::string>(&*value))
            *word = wordFromFile(control, *word);
        if (found.contains(control) || (rule && !isOfRightKind(*rule, *value))) {
            repaired.add(member.name);
            continue;
        }
        const SettingFit fit = rule ? makeFit(*rule, *value) : SettingFit::unknownChoice;
        if (fit == SettingFit::changed)
            repaired.add(member.name);
        if (fit == SettingFit::unknownChoice) {
            newer.addNew(member.name);
            unknownAutomationBytes += leastBytesInSong(control, *value);
            if (unknownAutomationBytes > mostUnknownAutomationBytes)
                return false;
        }
        found.emplace(std::move(control), std::move(*value));
        ++changes;
    }
    if (!repaired.empty())
        notes.addRepair(part, listOf(repaired));
    return true;
}

ReadTracks SongReader::readPattern(int number, FieldReader& fields)
{
    ReadTracks tracks{};
    const std::string part = patternName(number);
    NameList unknown;
    int leftOut = 0;
    for (const JsonMember& member : fields.list("cells").members()) {
        FieldReader cell(
            member.value, {"track", "step", "type", "pitch", "instrument", "velocity", "glide", "arpeggio"});
        const auto track = cell.exact("track", 1, isOld ? oldTrackCount : tracksInPattern);
        const auto step = cell.exact("step", 1, stepCount);
        const auto read = readSlot(cell);
        Slot* slot = track && step ? &tracks.at(static_cast<std::size_t>(*track - 1))
                                          .at(static_cast<std::size_t>(*step - 1))
                                   : nullptr;
        if (!slot || !read || *slot != Slot{Empty{}}) {
            ++leftOut;
            continue;
        }
        *slot = *read;
        unknown.addNew(cell.takeUnknown());
        if (!cell.clean())
            notes.add(part + ", track " + std::to_string(*track) + ", step " + std::to_string(*step), cell);
    }
    notes.add(part, fields);
    // One line for the whole pattern, because a newer app may have added something to every note.
    notes.addUnknown(part, unknown);
    notes.addLeftOut(leftOut, "slot of " + part, "slots of " + part);
    return tracks;
}

std::optional<Slot> SongReader::readSlot(FieldReader& fields)
{
    const auto type = fields.any("type").text();
    if (type == "stop")
        return Stop{};
    if (type == "break")
        return PatternBreak{};
    if (type != "note")
        return std::nullopt;
    const auto pitch = fields.nearest("pitch", Pitch::lowest, Pitch::highest);
    if (!pitch)
        return std::nullopt;
    Note note;
    note.pitch = Pitch(*pitch);
    note.instrument = fields.bounded("instrument", note.instrument);
    note.velocity = fields.bounded("velocity", note.velocity);
    note.glide = fields.flag("glide", false);
    if (fields.has("arpeggio"))
        note.arp = readArp(fields);
    return note;
}

/// A value that is missing or wrong is off, and in the first place it is the note itself. Without a list, the note is an
/// ordinary one.
std::optional<ArpPitches> SongReader::readArp(FieldReader& fields)
{
    const JsonValue list = fields.list("arpeggio");
    if (!list.exists())
        return std::nullopt;
    ArpPitches arp;
    std::size_t place = 0;
    bool isRight = true;
    for (const JsonMember& member : list.members()) {
        const auto number = member.value.number();
        if (place == ArpPitches::count) {
            isRight = false;
        } else if (number) {
            constexpr double furthest = ArpPitches::furthest;
            const double semitones = std::clamp(std::round(*number), -furthest, furthest);
            isRight = isRight && semitones == *number;
            arp.set(place, static_cast<int>(semitones));
        } else if (member.value.text() == "off") {
            arp.set(place, std::nullopt); // Also in the first place, in an older song.
        } else {
            isRight = false;
        }
        if (++place > ArpPitches::count)
            break;
    }
    if (!isRight || place != ArpPitches::count)
        fields.markRepaired("arpeggio");
    return arp;
}

/// The text and its tree are released before the finished song is measured, which takes as much memory again.
Result<OpenedSong> readParts(std::string_view text, const SoundRules& rules)
{
    std::optional<Error> error;
    const auto tree = readTree(text, songFile, error);
    if (!tree)
        return *error;
    FieldReader file(tree->root(), {"format", "formatVersion", "oldestReader", "savedBy", "song", "shape", "tracks",
                                    "trackGroups", "effects", "master", "instruments", "savedSounds", "patterns",
                                    "order"});
    SongReader reader(file, rules);
    if (const auto refused = reader.read())
        return *refused;
    // A mixed file can require reader 35 and still use group places 5 to 8.
    static_assert(groupPlaceCount == 4, "Remove the temporary reader guard when integrating #1550");
    const auto required = file.any("oldestReader").number();
    if (required == 34 || (required == padAssignmentsVersion && reader.notes.report.keepOriginal()))
        return Error{ErrorKind::newerVersion, "This song needs a newer version of " ICONSEQUENCE_PRODUCT_NAME "."};
    return OpenedSong{std::move(reader.song), std::move(reader.notes.report)};
}

void fillArpeggiators(Song& song, const SoundRules& rules)
{
    const ArpeggiatorUse use(song);
    int number = 0;
    for (Instrument& sound : song.instruments)
        fillArpeggiator(sound.controls, rules, use.has(++number));
    for (Instrument& sound : song.savedSounds)
        fillArpeggiator(sound.controls, rules, false);
}

void addSoundsThatDiffer(OpenedSong& opened, const SoundRules& rules)
{
    if (!rules.soundsDifferentNow)
        return;
    const Song& song = opened.song;
    int number = 0;
    for (const Instrument& sound : song.instruments) {
        ++number;
        if (rules.soundsDifferentNow(sound, song, number))
            opened.report.differentSounds.add("Instrument " + std::to_string(number) + ": " + sound.name);
    }
    for (const Instrument& sound : song.savedSounds)
        if (rules.soundsDifferentNow(sound, song, 0))
            opened.report.differentSounds.add("Saved sound \"" + sound.name + '"');
}

} // namespace

Result<OpenedSong> songFromText(std::string_view text, const SoundRules& rules)
{
    auto read = readParts(text, rules);
    if (!read)
        return read;
    OpenedSong opened = std::move(read).value();
    fillArpeggiators(opened.song, rules);
    opened.song = finishedSong(std::move(opened.song), rules);
    addSoundsThatDiffer(opened, rules);
    if (rules.bringSongUpToDate)
        opened.song = finishedSong(rules.bringSongUpToDate(std::move(opened.song)), rules);
    if (!writeFinishedSong(opened.song, rules))
        return tooBigToOpen(songFile);
    if (findProblem(opened.song))
        return damagedFile(songFile);
    return opened;
}

Result<std::string> songToText(const Song& song, const SoundRules& rules)
{
    if (auto problem = findProblem(song))
        return Error{ErrorKind::refused, std::move(*problem)};
    const Song finished = finishedSong(song, rules);
    for (const auto* sounds : {&finished.instruments, &finished.savedSounds})
        for (const Instrument& sound : *sounds)
            if (const Status whole = findBrokenSetting(sound); !whole)
                return whole.error();
    if (const Status whole = findBrokenChange(finished); !whole)
        return whole.error();
    // Two names that differ only in bytes that are not UTF-8 are the same by now.
    if (auto problem = findProblem(finished))
        return Error{ErrorKind::refused, std::move(*problem)};
    auto text = writeFinishedSong(finished, rules);
    if (!text)
        return tooBigToSave(songFile);
    return std::move(*text);
}

Status checkSongFits(const Song& song, const SoundRules& rules)
{
    const auto text = songToText(song, rules);
    return text ? Status(Done{}) : Status(text.error());
}

NamedEffect finishedEffect(NamedEffect preset)
{
    preset.name = std::string(firstCharacters(validText(preset.name), longestInstrumentName));
    preset.settings = settingsOfPreset(preset.settings);
    return preset;
}

Result<std::string> effectToText(const NamedEffect& preset)
{
    if (std::holds_alternative<NoEffect>(preset.settings))
        return Error{ErrorKind::refused, "There is no effect to save."};
    auto text = writeFinishedPreset(finishedEffect(preset));
    if (!text)
        return tooBigToSave(effectFile);
    return std::move(*text);
}

Result<OpenedEffect> effectFromText(std::string_view text)
{
    std::optional<Error> error;
    const auto tree = readTree(text, effectFile, error);
    if (!tree)
        return *error;
    FieldReader file(
        tree->root(), {"format", "formatVersion", "oldestReader", "savedBy", "name", "kind", "on", "settings"});
    const SoundRules none;
    SongReader reader(file, none);
    if (const auto refused = readHead(file, effectFile, reader.notes))
        return *refused;
    if (!file.any("kind").text())
        return damagedFile(effectFile);
    const std::string name = file.text("name", longestInstrumentName, "Preset");
    const Effect effect = reader.readEffect("The preset", file);
    if (std::holds_alternative<NoEffect>(effect))
        return Error{ErrorKind::newerVersion, "This preset is for an effect that needs a newer version of "
                                              ICONSEQUENCE_PRODUCT_NAME "."};
    reader.notes.add("The preset", file);
    return OpenedEffect{finishedEffect({name, effect}), std::move(reader.notes.report)};
}

} // namespace iconsequence
