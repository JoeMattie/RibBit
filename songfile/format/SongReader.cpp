#include "songfile/format/CleanText.h"
#include "songfile/format/FieldReader.h"
#include "songfile/format/FileNotes.h"
#include "songfile/format/FileWriter.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundReader.h"
#include "songfile/format/SoundText.h"

#include <cmath>
#include <map>
#include <optional>
#include <set>
#include <utility>

namespace iconsequence {

namespace {

constexpr int highestPatternNumber = mostPatterns - 1;

std::string patternName(int number)
{
    return (number < 10 ? "Pattern 0" : "Pattern ") + std::to_string(number);
}

bool isEmpty(const Pattern& pattern)
{
    return pattern == Pattern{.id = pattern.id};
}

/// Reads the parts of a song file one after the other. It keeps the song within limits while it reads, so
/// that a small file cannot make a huge song.
class SongReader {
public:
    SongReader(FieldReader& source, const SoundRules& soundRules) : file(source), rules(soundRules) {}

    std::optional<Error> read();

    Song song;
    FileNotes notes;

private:
    bool readOrder(JsonValue list);
    void readSongFields(JsonValue source);
    void readTracks();
    void readTrack(int track, JsonValue source);
    void readMaster();
    bool readInstruments();
    void fillInstruments(std::map<int, Instrument> found, bool listMissing);
    bool readSavedSounds();
    void readPatterns(JsonValue list);
    Pattern readPattern(int number, FieldReader& fields);
    std::optional<Slot> readSlot(FieldReader& fields);

    FieldReader& file;
    const SoundRules& rules;
};

std::optional<Error> SongReader::read()
{
    if (auto refused = readHead(file, songFile, notes))
        return refused;
    const JsonValue songFields = file.object("song");
    const JsonValue patterns = file.list("patterns");
    const JsonValue order = file.list("order");
    if (!songFields.exists() || !patterns.exists() || !order.exists())
        return damagedFile(songFile);
    if (!readOrder(order))
        return tooBigToOpen(songFile);
    if (song.order.empty())
        return damagedFile(songFile);

    readSongFields(songFields);
    readTracks();
    readMaster();
    if (!readInstruments() || !readSavedSounds())
        return tooBigToOpen(songFile);
    readPatterns(patterns);
    notes.add("The file", file);
    return std::nullopt;
}

/// Whether the order is short enough.
bool SongReader::readOrder(JsonValue list)
{
    int leftOut = 0;
    for (const JsonMember& entry : list.members()) {
        const double number = std::round(entry.value.number().value_or(-1));
        if (number < 0 || number > highestPatternNumber) {
            ++leftOut;
            continue;
        }
        if (number != entry.value.number())
            notes.addRepair("The order", "a number that was not whole");
        song.order.push_back(patternWithNumber(static_cast<int>(number)));
        if (song.order.size() > mostOrderEntries)
            return false;
    }
    notes.addLeftOut(leftOut, "position that named no pattern", "positions that named no pattern");
    return true;
}

void SongReader::readSongFields(JsonValue source)
{
    FieldReader fields(source, {"title", "author", "comment", "tempo", "shuffle"});
    song.name = fields.text("title", longestSongName, "New song");
    song.author = fields.text("author", longestAuthor, "");
    song.comment = fields.text("comment", longestComment, "");
    song.tempo = fields.bounded("tempo", song.tempo);
    song.shuffle = fields.bounded("shuffle", song.shuffle);
    notes.add("The song", fields);
}

void SongReader::readTracks()
{
    const JsonValue list = file.list("tracks");
    if (!list.exists())
        return;
    int track = 0;
    for (const JsonMember& member : list.members())
        if (track < trackCount)
            readTrack(track++, member.value);
    if (list.members().size() != trackCount)
        notes.addRepair("The tracks", std::to_string(list.members().size()) + " in the file instead of 8");
}

void SongReader::readTrack(int track, JsonValue source)
{
    TrackSettings& settings = song.tracks[static_cast<std::size_t>(track)];
    const std::string part = "Track " + std::to_string(track + 1);
    FieldReader fields(source, {"volume", "mute", "solo"});
    settings.volume = fields.bounded("volume", settings.volume);
    settings.mute = fields.flag("mute", settings.mute);
    settings.solo = fields.flag("solo", settings.solo);
    notes.add(part, fields);
}

void SongReader::readMaster()
{
    const JsonValue source = file.object("master");
    if (!source.exists())
        return;
    FieldReader fields(source, {"volume"});
    song.masterVolume = fields.bounded("volume", song.masterVolume);
    notes.add("The master", fields);
}

/// Whether every sound is within the limit for unknown settings.
bool SongReader::readInstruments()
{
    const JsonValue list = file.list("instruments");
    std::map<int, Instrument> found;
    int leftOut = 0;
    for (const JsonMember& member : list.members()) {
        FieldReader fields(member.value, {"number", "name", "drum", "synthVersion", "settings"});
        const auto number = fields.exact("number", InstrumentNumber::lowest, InstrumentNumber::highest);
        if (!number || found.contains(*number)) {
            ++leftOut;
            continue;
        }
        const std::string part = "Instrument " + std::to_string(*number);
        auto sound = readSound(fields, part, part, rules, notes);
        if (!sound)
            return false;
        found.emplace(*number, std::move(*sound));
        notes.add(part, fields);
    }
    notes.addLeftOut(leftOut, "instrument without a valid number of its own",
                     "instruments without a valid number of their own");
    fillInstruments(std::move(found), !list.exists());
    return true;
}

/// Puts the instruments in a row. A gap gets the starting sound, and so does a song without any instrument.
void SongReader::fillInstruments(std::map<int, Instrument> found, bool listMissing)
{
    const int highest = found.empty() ? 1 : found.rbegin()->first;
    for (int number = 1; number <= highest; ++number) {
        if (const auto instrument = found.find(number); instrument != found.end()) {
            song.instruments.push_back(std::move(instrument->second));
            continue;
        }
        const std::string name = "Instrument " + std::to_string(number);
        Instrument startingSound;
        startingSound.name = name;
        startingSound.synthVersion = rules.newestSynth;
        song.instruments.push_back(finishedSound(std::move(startingSound), rules));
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

void SongReader::readPatterns(JsonValue list)
{
    const std::set<PatternId> played(song.order.begin(), song.order.end());
    std::set<int> numbers;
    int leftOut = 0;
    for (const JsonMember& member : list.members()) {
        FieldReader fields(member.value, {"number", "cells"});
        const auto number = fields.exact("number", 0, highestPatternNumber);
        if (!number || !numbers.insert(*number).second) {
            ++leftOut;
            continue;
        }
        const Pattern pattern = readPattern(*number, fields);
        if (isEmpty(pattern) && !played.contains(pattern.id))
            continue;
        song.patterns.push_back(pattern);
    }
    notes.addLeftOut(leftOut, "pattern without a valid number of its own",
                     "patterns without a valid number of their own");
}

Pattern SongReader::readPattern(int number, FieldReader& fields)
{
    Pattern pattern{.id = patternWithNumber(number)};
    const std::string part = patternName(number);
    NameList unknown;
    int leftOut = 0;
    for (const JsonMember& member : fields.list("cells").members()) {
        FieldReader cell(member.value, {"track", "step", "type", "pitch", "instrument", "velocity", "glide"});
        const auto track = cell.exact("track", 1, trackCount);
        const auto step = cell.exact("step", 1, stepCount);
        const auto slot = readSlot(cell);
        if (!track || !step || !slot || pattern.at({*track - 1, *step - 1}) != Slot{Empty{}}) {
            ++leftOut;
            continue;
        }
        pattern.at({*track - 1, *step - 1}) = *slot;
        unknown.addNew(cell.takeUnknown());
        if (!cell.clean())
            notes.add(part + ", track " + std::to_string(*track) + ", step " + std::to_string(*step), cell);
    }
    notes.add(part, fields);
    // One line for the whole pattern, because a newer app may have added something to every note.
    notes.addUnknown(part, unknown);
    notes.addLeftOut(leftOut, "slot of " + part, "slots of " + part);
    return pattern;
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
    return note;
}

/// The text and its tree are released before the finished song is measured, which takes as much memory again.
Result<OpenedSong> readParts(std::string_view text, const SoundRules& rules)
{
    std::optional<Error> error;
    const auto tree = readTree(text, songFile, error);
    if (!tree)
        return *error;
    FieldReader file(tree->root(), {"format", "formatVersion", "oldestReader", "savedBy", "song", "tracks", "master",
                                    "instruments", "savedSounds", "patterns", "order"});
    SongReader reader(file, rules);
    if (const auto refused = reader.read())
        return *refused;
    return OpenedSong{std::move(reader.song), std::move(reader.notes.report)};
}

} // namespace

Result<OpenedSong> songFromText(std::string_view text, const SoundRules& rules)
{
    auto read = readParts(text, rules);
    if (!read)
        return read;
    OpenedSong opened = std::move(read).value();
    opened.song = finishedSong(std::move(opened.song), rules);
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

} // namespace iconsequence
