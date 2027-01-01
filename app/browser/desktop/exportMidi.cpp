#include "app.h"
#include "exportMidi.h"

#include "export/midi/MidiFile.h"
#include "export/render/HeardSong.h"
#include "songfile/storage/FileNames.h"
#include "synth/ToText.h"

namespace iconsequence {
namespace {
struct Download {
    std::string name;
    std::vector<std::byte> bytes;
};
Download pending;
} // namespace

void downloadMidi(SongDesk& desk, const Song& song)
{
    if (const auto why = whyNoNotesToExport(song))
        return desk.askAboutSong(questions::nothingToExport(*why), {});

    auto midi = makeMidiFile(song);
    const auto title = toText(song.name).trim().toStdString();
    pending = {fileNameFor(title, "New song") + " " + std::to_string(song.tempo.value()) + " BPM.mid",
               std::move(midi.bytes)};

    juce::StringArray details{questions::leftOut(leftOutTracks(song))};
    if (midi.tracksWithNotes > midiChannelCount)
        details.add("It has " + juce::String(midi.tracksWithNotes) + " tracks. FL Studio may join some of them.");
    details.removeEmptyStrings();
    if (!details.isEmpty())
        desk.ask({.title = "Export MIDI", .text = details.joinIntoString("\n"), .lines = {}, .answers = {{"OK"}}}, {});
}

extern "C" [[clang::export_name("midiData")]] const std::byte* midiData()
{
    return pending.bytes.empty() ? nullptr : pending.bytes.data();
}

extern "C" [[clang::export_name("midiSize")]] size_t midiSize()
{
    return pending.bytes.size();
}

extern "C" [[clang::export_name("midiName")]] const char* midiName()
{
    return pending.name.c_str();
}

extern "C" [[clang::export_name("midiRelease")]] void midiRelease()
{
    pending = {};
}
} // namespace iconsequence
