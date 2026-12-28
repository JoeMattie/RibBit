#include "ExportRig.h"

#if JUCE_MAC
#include <AudioToolbox/AudioToolbox.h>
#endif

using namespace iconsequence;
using juce::KeyPress;
using test::atEachPageSize;
using test::DeskRig;
using test::ExportPage;
using test::offeredBy;
using test::SettingsFile;
using test::tune;

namespace {
const juce::String wavFile = "WAV";
const juce::String mp3File = "MP3, a much smaller file";
const juce::String midiFile = "MIDI, only the notes";

const KeyPress returnKey{KeyPress::returnKey}, tabKey{KeyPress::tabKey}, leftKey{KeyPress::leftKey},
    rightKey{KeyPress::rightKey};

constexpr ExportChoices asMidi{.format = ExportFormat::midi};
const Error noEncoder{ErrorKind::encoderMissing, "This computer cannot make MP3 files yet. WAV works."};

template <typename Rig>
struct WithMidi : Rig {
    using Rig::Rig;
    const juce::File midi = this->folders.exports.getChildFile("Night bus 180 BPM.mid"); // The tempo of tune().
};
using MidiRig = WithMidi<test::Exporting<DeskRig>>;
using MidiPage = WithMidi<ExportPage>;

bool shows(ExportPage& rig, const juce::String& option)
{
    return rig.button(option).getParentComponent()->isVisible();
}

// The one line that is there for MIDI only.
juce::String lineShownBy(ExportPage& rig)
{
    const auto* line = test::partOf<juce::Label>(*test::partOf<ExportChoicesView>(*rig.box()));
    REQUIRE(line != nullptr);
    return line->isVisible() ? line->getText() : juce::String{};
}

// Two instruments on one track, and one of them on another.
Song twoSounds()
{
    auto song = test::songCalled("Night bus");
    song.instruments = {Instrument{.name = "Bass"}, Instrument{.name = "Lead"}};
    slotIn(song, 0, {0, 0}) = Note{.pitch = Pitch{48}};
    slotIn(song, 0, {0, 4}) = Note{.pitch = Pitch{55}, .glide = true};
    slotIn(song, 0, {0, 8}) = Note{.pitch = Pitch{72}, .instrument = InstrumentNumber{2}};
    slotIn(song, 0, {5, 2}) = Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{2}};
    slotIn(song, 0, {5, 3}) = Stop{};
    slotIn(song, 0, {7, 12}) = PatternBreak{};
    return song;
}
const juce::StringArray tracksOfTwoSounds{"Night bus:", "T1 01 Bass: 48 0-825 55 800-1600", "T1 02 Lead: 72 1600-2400",
                                          "T6 02 Lead: 60 400-600"};

juce::String inWords(int pitch, double start, double end)
{
    return " " + juce::String(pitch) + " " + juce::String(juce::roundToInt(start)) + "-" +
           juce::String(juce::roundToInt(end));
}

// The tracks of a file as JUCE reads them, with their names and notes.
juce::StringArray readByJuce(const juce::File& file)
{
    juce::FileInputStream stream{file};
    REQUIRE(stream.openedOk());
    juce::MidiFile midi;
    int format = 0;
    REQUIRE(midi.readFrom(stream, true, &format));
    CHECK(format == 1);
    CHECK(midi.getTimeFormat() == 800);
    juce::StringArray tracks;
    for (int number = 0; number < midi.getNumTracks(); ++number) {
        juce::String name, notes;
        for (const auto* event : *midi.getTrack(number)) {
            const auto& message = event->message;
            if (message.isTrackNameEvent())
                name = message.getTextFromTextMetaEvent();
            if (message.isNoteOn()) {
                REQUIRE(event->noteOffObject != nullptr);
                notes += inWords(message.getNoteNumber(), message.getTimeStamp(),
                                 event->noteOffObject->message.getTimeStamp());
            }
        }
        tracks.add(name + ":" + notes);
    }
    return tracks;
}

#if JUCE_MAC
// The same from the reader in macOS. It only reads: nothing plays, and no MIDI device is involved.
juce::StringArray readByMac(const juce::File& file)
{
    MusicSequence sequence = nullptr;
    REQUIRE(NewMusicSequence(&sequence) == noErr);
    const juce::ScopeGuard disposing{[&] { DisposeMusicSequence(sequence); }};
    const auto bytes = test::bytesOf(file);
    const auto* data = CFDataCreate(nullptr, reinterpret_cast<const UInt8*>(bytes.data()), std::ssize(bytes));
    const auto result = MusicSequenceFileLoadData(sequence, data, kMusicSequenceFile_MIDIType, 0);
    CFRelease(data);
    REQUIRE(result == noErr);

    UInt32 count = 0;
    REQUIRE(MusicSequenceGetTrackCount(sequence, &count) == noErr);
    juce::StringArray tracks;
    for (UInt32 number = 0; number < count; ++number) {
        MusicTrack track = nullptr;
        REQUIRE(MusicSequenceGetIndTrack(sequence, number, &track) == noErr);
        MusicEventIterator event = nullptr;
        REQUIRE(NewMusicEventIterator(track, &event) == noErr);
        juce::String name, notes;
        Boolean isThere = false;
        while (MusicEventIteratorHasCurrentEvent(event, &isThere) == noErr && isThere) {
            MusicTimeStamp beat = 0;
            MusicEventType type = 0;
            const void* content = nullptr;
            UInt32 size = 0;
            MusicEventIteratorGetEventInfo(event, &beat, &type, &content, &size);
            if (type == kMusicEventType_MIDINoteMessage) {
                const auto& note = *static_cast<const MIDINoteMessage*>(content);
                notes += inWords(note.note, beat * 800, (beat + double{note.duration}) * 800);
            }
            if (type == kMusicEventType_Meta) {
                const auto& meta = *static_cast<const MIDIMetaEvent*>(content);
                constexpr int trackName = 3;
                if (meta.metaEventType == trackName)
                    name = juce::String::fromUTF8(reinterpret_cast<const char*>(meta.data),
                                                  static_cast<int>(meta.dataLength));
            }
            MusicEventIteratorNextEvent(event);
        }
        DisposeMusicEventIterator(event);
        tracks.add(name + ":" + notes);
    }
    return tracks;
}
#endif
} // namespace

TEST_CASE("the mouse picks MIDI, which has one line to read and nothing more to choose")
{
    atEachPageSize([](juce::Point<int> size) {
        MidiPage rig{size};
        rig.openWindow();
        const auto placeOfExport = rig.button("Export").getBounds();
        CHECK(lineShownBy(rig).isEmpty());
        rig.click(rig.button(midiFile));
        CHECK(rig.isOn(midiFile));
        CHECK_FALSE(rig.isOn(wavFile));
        CHECK(lineShownBy(rig) == "MIDI carries the notes, not the sounds.");
        for (const auto* text : {"16-bit", "High, 320 kbps", "Stop exactly at the last step"})
            CHECK_FALSE(shows(rig, text));
        CHECK(rig.button("Export").getBounds() == placeOfExport); // Nothing jumps under the pointer.
        for (const auto& text : {wavFile, mp3File, midiFile}) {
            CAPTURE(text);
            const auto& button = rig.button(text);
            CHECK(button.getHeight() >= look::size::touchTarget);
            CHECK(juce::GlyphArrangement::getStringWidthInt(look::font::body(), text) < button.getWidth() - 12);
        }

        SUBCASE("Export")
        {
            rig.rest();
            rig.click(rig.button("Export"));
            CHECK(rig.windows->heading == "Export MIDI");
            CHECK(rig.windows->startedAt == rig.midi);
            rig.windows->choose(rig.midi);
            rig.settle();
            CHECK(rig.asked().contains("Exported"));
            CHECK(rig.asked().contains("Night bus 180 BPM.mid"));
            CHECK(readByJuce(rig.midi)[0] == "Night bus:");
        }
        SUBCASE("back to WAV")
        {
            rig.click(rig.button(wavFile));
            CHECK(lineShownBy(rig).isEmpty());
            CHECK(shows(rig, "16-bit"));
            CHECK(shows(rig, "Stop exactly at the last step"));
        }
    });
}

TEST_CASE("the keyboard picks MIDI, also past MP3 when that is greyed out")
{
    atEachPageSize([](juce::Point<int> size) {
        MidiPage rig{size};
        int steps = 2;
        SUBCASE("with an encoder for MP3") {}
        SUBCASE("without one, as on every Mac")
        {
            rig.mp3EncoderMaker = [](int) -> Result<std::unique_ptr<Mp3Encoder>> { return noEncoder; };
            steps = 1;
        }
        rig.openWindow();
        rig.type(tabKey);
        rig.type(tabKey); // Goes round to the top.
        for (int step = 0; step < steps; ++step)
            rig.type(rightKey);
        CHECK(rig.isOn(midiFile));
        rig.type(rightKey); // It is the last one.
        CHECK(rig.isOn(midiFile));
        for (int step = 0; step < steps; ++step)
            rig.type(leftKey);
        CHECK(rig.isOn(wavFile));
        for (int step = 0; step < steps; ++step)
            rig.type(rightKey);
        if (!rig.desk.question()->exportOffer->mp3Help.isEmpty())
            rig.type(tabKey); // Only on Windows without an encoder: the link to what is missing.
        rig.type(tabKey); // There is no other row, so this is Export.
        CHECK(rig.button("Export").hasKeyboardFocus(false));
        rig.rest();
        rig.type(returnKey);
        CHECK(rig.windows->heading == "Export MIDI");
    });
}

TEST_CASE("other programs read the file with its tracks apart")
{
    MidiRig rig{twoSounds()};
    const auto file = rig.folders.exports.getChildFile("Night bus 120 BPM.mid");
    rig.askForName(asMidi);
    CHECK(rig.windows->startedAt == file);
    rig.windows->choose(file);
    rig.settle();
    CHECK(readByJuce(file) == tracksOfTwoSounds);
#if JUCE_MAC
    CHECK(readByMac(file) == tracksOfTwoSounds);
#endif
}

TEST_CASE("an export as MIDI changes neither the song nor Undo, the unsaved sign or the music")
{
    MidiRig rig;
    bool isSaved = false;
    SUBCASE("a saved song")
    {
        rig.saveOpenSongAs("Bus");
        isSaved = true;
    }
    SUBCASE("a song with unsaved changes")
    {
        rig.saveOpenSongAs("Bus");
        rig.edit(180);
        rig.edit(181);
    }
    const auto song = rig.app.editor.snapshot();
    const auto canUndo = rig.app.editor.canUndo();
    const auto openFile = rig.desk.file();
    rig.app.workspace.togglePlay();
    const auto file = rig.folders.exports.getChildFile("Tune.mid");
    rig.exportTo(file, asMidi);
    CHECK(rig.asked().contains("Exported"));
    CHECK(file.existsAsFile());
    CHECK(rig.app.workspace.isPlaying());
    CHECK(rig.app.editor.snapshot() == song);
    CHECK(rig.app.editor.canUndo() == canUndo);
    CHECK(rig.desk.hasUnsavedChanges() == !isSaved);
    CHECK(rig.desk.file() == openFile);
    CHECK(rig.keeper->allSaves.empty());
    CHECK(rig.scratchFiles() == 0);
    rig.answer("Show in folder");
    CHECK(rig.shownInFolder == std::vector{file});
}

TEST_CASE("an export as MIDI never replaces a file without the question")
{
    MidiRig rig;
    rig.putOnDisk(rig.midi, "Another tune");
    rig.askForName(asMidi);
    CHECK(rig.windows->startedAt == rig.midi.getSiblingFile("Night bus 180 BPM 2.mid"));
    rig.windows->choose(rig.midi, false); // The system has not asked.
    rig.settle();
    CHECK(rig.asked().contains("There already is a file"));
    CHECK(rig.midi.loadFileAsString() == "Another tune");
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK(rig.midi.loadFileAsString() == "Another tune");
        CHECK(rig.desk.question() == nullptr);
    }
    SUBCASE("Replace")
    {
        rig.answer("Replace");
        CHECK(rig.asked().contains("Exported"));
        CHECK(readByJuce(rig.midi)[0] == "Night bus:");
    }
    CHECK(rig.filesIn(rig.folders.exports) == 1);
}

TEST_CASE("the app remembers MIDI, also where MP3 is greyed out")
{
    const SettingsFile settings;
    {
        MidiRig rig{tune(), settings.open()};
        rig.exportTo(rig.midi, asMidi);
    }
    MidiRig rig{tune(), settings.open()};
    rig.mp3EncoderMaker = [](int) -> Result<std::unique_ptr<Mp3Encoder>> { return noEncoder; };
    rig.desk.exportSound();
    CHECK(offeredBy(rig) == asMidi);
}

TEST_CASE("a song with Master at 0 can be exported as MIDI, and as sound the app says why not")
{
    auto song = tune();
    song.masterVolume = Volume{0};
    MidiRig rig{song};
    SUBCASE("MIDI")
    {
        rig.exportTo(rig.midi, asMidi);
        CHECK(rig.asked().contains("Exported"));
    }
    SUBCASE("WAV")
    {
        rig.desk.exportSound();
        rig.answer("Export");
        CHECK_FALSE(rig.windows->isOpen());
        CHECK(rig.asked().contains("nothing to export"));
        CHECK(rig.askedText().contains("Master"));
        rig.answer("OK");
        CHECK(rig.desk.question() == nullptr);
    }
}

TEST_CASE("the end names the tracks that are left out, and says when FL Studio may join some")
{
    // One note for each instrument, all on track 9, and one on track 1.
    const auto songWith = [](int instruments) {
        auto song = test::songCalled("Night bus");
        song.instruments.clear();
        for (int number = 1; number <= instruments; ++number) {
            song.instruments.push_back({.name = "Sound"});
            slotIn(song, 0, {8, number - 1}) = Note{.instrument = InstrumentNumber{number}};
        }
        slotIn(song, 0, {0, 0}) = Note{};
        return song;
    };
    const auto endFor = [](const Song& song) {
        MidiRig rig{song};
        rig.exportTo(rig.midi, asMidi);
        CHECK(rig.asked().contains("Exported"));
        return rig.askedText().fromFirstOccurrenceOf("\n", false, false);
    };
    CHECK(endFor(songWith(15)).isEmpty()); // 16 tracks.
    CHECK(endFor(songWith(16)) == "It has 17 tracks. FL Studio may join some of them.");
    auto song = songWith(16);
    song.tracks[0].mute = true;
    CHECK(endFor(song) == "Left out: track 1 (muted).");
    song = songWith(17);
    song.tracks[0].mute = true;
    CHECK(endFor(song) == "Left out: track 1 (muted).\nIt has 17 tracks. FL Studio may join some of them.");
}

TEST_CASE("an export as MIDI that cannot be saved says why, and keeps the older file")
{
    struct Failure {
        DiskResult result;
        const char* why;
    };
    for (const auto& failure : {Failure{DiskResult::full, "Not enough space on this drive."},
                                Failure{DiskResult::notAllowed, "Saving here is not allowed."},
                                Failure{DiskResult::failed, "The file could not be written."}}) {
        CAPTURE(juce::String(failure.why));
        MidiRig rig;
        DeskRig::putOnDisk(rig.midi, "Another tune");
        // MIDI goes the same way as pictures, and not through the disk for exports as sound.
        rig.spareDisk.insteadOfMakeFile = [result = failure.result,
                                           exports = pathTo(rig.folders.exports)](const auto& path) {
            return path.parent_path() == exports ? std::optional{result} : std::nullopt;
        };
        rig.exportTo(rig.midi, asMidi);
        CHECK(rig.asked().contains("was not saved"));
        CHECK(rig.askedText().startsWith(failure.why));
        CHECK(rig.midi.loadFileAsString() == "Another tune");
        CHECK(rig.filesIn(rig.folders.exports) == 1);
        CHECK(rig.scratchFiles() == 0);
    }
}

TEST_CASE("after a full drive, an export as MIDI can be tried again, go to another place or be cancelled")
{
    MidiRig rig;
    rig.spareDisk.writesUntilFull = 0;
    rig.exportTo(rig.midi, asMidi);
    REQUIRE(rig.asked().contains("was not saved"));
    CHECK(rig.askedText().startsWith("There is no space left on the drive"));
    CHECK_FALSE(rig.midi.existsAsFile());
    rig.spareDisk.writesUntilFull.reset();
    SUBCASE("Try again")
    {
        rig.answer("Try again");
        CHECK(rig.asked().contains("Exported"));
        CHECK(readByJuce(rig.midi)[0] == "Night bus:");
    }
    SUBCASE("Other place")
    {
        rig.answer("Other place");
        REQUIRE(rig.windows->isOpen());
        CHECK(rig.windows->heading == "Export MIDI");
        const auto other = rig.folders.exports.getChildFile("Other.mid");
        rig.windows->choose(other);
        rig.settle();
        CHECK(rig.asked().contains("Exported"));
        CHECK(readByJuce(other)[0] == "Night bus:");
        CHECK_FALSE(rig.midi.existsAsFile());
    }
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK(rig.desk.question() == nullptr);
        CHECK_FALSE(rig.midi.existsAsFile());
    }
}

TEST_CASE("Cancel in the system's window makes no MIDI file, and the next export works")
{
    MidiRig rig;
    rig.askForName(asMidi);
    rig.windows->cancel();
    rig.settle();
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.filesIn(rig.folders.exports) == 0);
    CHECK(rig.scratchFiles() == 0);
    rig.exportTo(rig.midi);
    CHECK(rig.asked().contains("Exported"));
    CHECK(rig.midi.existsAsFile());
}
