#include "songfile/format/FileWriter.h"

#include "songfile/format/FileKind.h"
#include "songfile/format/FileLimits.h"
#include "songfile/format/JsonWriter.h"

#include <cmath>
#include <utility>

namespace iconsequence {

namespace {

/// Remembers whether every sound that it wrote kept to the limit for unknown settings.
class FileWriter {
public:
    explicit FileWriter(const SoundRules& soundRules) : rules(soundRules) {}

    void beginFile(const FileKind& kind);
    void writeSong(const Song& song);
    void writeSound(const Instrument& sound);

    std::optional<std::string> finish();

private:
    void writeSongFields(const Song& song);
    void writeTrack(const TrackSettings& track);
    void writeInstrument(int number, const Instrument& sound);
    void writeSoundFields(const Instrument& sound);
    void writeSettings(const Instrument& sound);
    void writeSetting(const SettingRule* rule, const ControlValue& value);
    void writePattern(const Pattern& pattern);
    void writeCell(SlotPosition position, const Slot& slot);

    void text(std::string_view name, std::string_view value);
    void whole(std::string_view name, int value);
    void flag(std::string_view name, bool value);

    const SoundRules& rules;
    JsonWriter json;
    bool withinLimits = true;
};

bool isUnknown(const SettingRule* rule, ControlValue value)
{
    return !rule || makeFit(*rule, value) == SettingFit::unknownChoice;
}

void FileWriter::beginFile(const FileKind& kind)
{
    json.beginObject();
    text("format", kind.format);
    whole("formatVersion", formatVersion);
    whole("oldestReader", oldestReader);
    text("savedBy", "iConsequence " ICONSEQUENCE_VERSION);
}

std::optional<std::string> FileWriter::finish()
{
    json.endObject();
    withinLimits = withinLimits && json.deepestLevel() <= deepestLevel;
    std::string written = std::move(json).take();
    if (!withinLimits || written.size() > largestFile)
        return std::nullopt;
    return written;
}

void FileWriter::writeSong(const Song& song)
{
    writeSongFields(song);

    json.name("tracks");
    json.beginList();
    for (const TrackSettings& track : song.tracks)
        writeTrack(track);
    json.endList();

    json.name("master");
    json.beginObject();
    whole("volume", song.masterVolume.value());
    json.endObject();

    json.name("instruments");
    json.beginList();
    for (std::size_t index = 0; index < song.instruments.size(); ++index)
        writeInstrument(static_cast<int>(index) + InstrumentNumber::lowest, song.instruments[index]);
    json.endList();

    json.name("patterns");
    json.beginList();
    for (const Pattern& pattern : song.patterns)
        writePattern(pattern);
    json.endList();

    json.name("order");
    json.beginList();
    for (const PatternId id : song.order)
        json.whole(shownNumber(id));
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
    json.endObject();
}

void FileWriter::writeTrack(const TrackSettings& track)
{
    json.beginObject();
    whole("volume", track.volume.value());
    if (track.mute)
        flag("mute", true);
    if (track.solo)
        flag("solo", true);
    json.endObject();
}

void FileWriter::writeInstrument(int number, const Instrument& sound)
{
    json.beginObject();
    whole("number", number);
    writeSoundFields(sound);
    json.endObject();
}

void FileWriter::writeSound(const Instrument& sound)
{
    json.name("sound");
    json.beginObject();
    writeSoundFields(sound);
    json.endObject();
}

void FileWriter::writeSoundFields(const Instrument& sound)
{
    text("name", sound.name);
    flag("drum", sound.isDrum);
    whole("synthVersion", sound.synthVersion.value());
    writeSettings(sound);
}

void FileWriter::writeSettings(const Instrument& sound)
{
    json.name("settings");
    json.beginObject();
    std::size_t unknownBytes = 0;
    bool first = true;
    for (const auto& [id, value] : sound.controls) {
        const SettingRule* rule = rules.find(id);
        const std::size_t before = json.size();
        json.name(id);
        writeSetting(rule, value);
        // The first setting has no comma before it, but leaving it out would save the one after it.
        if (isUnknown(rule, value))
            unknownBytes += json.size() - before + (first ? 1 : 0);
        first = false;
    }
    json.endObject();
    withinLimits = withinLimits && unknownBytes <= mostUnknownBytes;
}

void FileWriter::writeSetting(const SettingRule* rule, const ControlValue& value)
{
    if (const auto* unknown = std::get_if<UnknownValue>(&value))
        json.compact(unknown->json);
    else if (const auto* choice = std::get_if<std::string>(&value))
        json.text(*choice);
    else if (rule && rule->whole)
        json.whole(std::llround(std::get<double>(value)));
    else
        json.number(std::get<double>(value));
}

void FileWriter::writePattern(const Pattern& pattern)
{
    json.beginObject();
    whole("number", shownNumber(pattern.id));
    json.name("cells");
    json.beginList();
    for (int track = 0; track < trackCount; ++track)
        for (int step = 0; step < stepCount; ++step)
            writeCell({track, step}, pattern.at({track, step}));
    json.endList();
    json.endObject();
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
    } else {
        text("type", std::holds_alternative<Stop>(slot) ? "stop" : "break");
    }
    json.endObject();
}

void FileWriter::text(std::string_view name, std::string_view value)
{
    json.name(name);
    json.text(value);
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

bool fitsIntoSong(const Instrument& sound, const SoundRules& rules)
{
    Song song = makeNewSong();
    song.instruments = {sound};
    return writeFinishedSong(song, rules).has_value();
}

} // namespace

std::optional<std::string> writeFinishedSong(const Song& song, const SoundRules& rules)
{
    FileWriter writer(rules);
    writer.beginFile(songFile);
    writer.writeSong(song);
    return writer.finish();
}

std::optional<std::string> writeFinishedSound(const Instrument& sound, const SoundRules& rules)
{
    if (!fitsIntoSong(sound, rules))
        return std::nullopt;
    FileWriter writer(rules);
    writer.beginFile(soundFile);
    writer.writeSound(sound);
    return writer.finish();
}

} // namespace iconsequence
