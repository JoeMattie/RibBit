#include "core/edit/SavedSoundCommands.h"
#include "core/edit/Editor.h"
#include "core/edit/InstrumentCommands.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace iconsequence;

namespace {

const InstrumentNumber first{1};
const InstrumentNumber second{2};

/// Two instruments, and nothing saved yet.
Song songWithTwoSounds()
{
    Song song = makeNewSong();
    song.instruments = {{.name = "Kick", .isDrum = true, .controls = {{"decay", 120.0}}},
        {.name = "Bass", .isDrum = false, .controls = {{"tune", 7.0}}, .colour = OwnColour{0x37, 0xc9, 0x71}}};
    return song;
}

std::vector<std::string> namesIn(const Song& song)
{
    std::vector<std::string> names;
    for (const Instrument& sound : song.savedSounds)
        names.push_back(sound.name);
    return names;
}

/// The change is made in one step, which Undo takes back and Redo brings again. Returns the song after it.
Song after(Editor& editor, const Command& command)
{
    const Song before = editor.song();
    REQUIRE(editor.apply(command).ok());
    const Song changed = editor.song();
    CHECK_FALSE(changed == before);
    REQUIRE(editor.undo().has_value());
    CHECK(editor.song() == before);
    REQUIRE(editor.redo().has_value());
    CHECK(editor.song() == changed);
    return changed;
}

void checkRefused(Editor& editor, const Command& command, const std::string& why)
{
    const auto before = editor.snapshot();
    const Status status = editor.apply(command);
    REQUIRE_FALSE(status.ok());
    CHECK(status.error().kind == ErrorKind::refused);
    CHECK(status.error().message == why);
    CHECK(editor.snapshot() == before);
}

const std::string isTaken = "This song already has a saved sound with this name.";
const std::string isGone = "This song does not have that saved sound any more.";

} // namespace

TEST_CASE("a saved sound is a copy of the instrument, which takes its name in the same step")
{
    Editor editor{songWithTwoSounds()};
    editor.markSaved();
    const Song song = after(editor, saveSound(first, "Kick 1"));
    CHECK(editor.hasUnsavedChanges());
    CHECK(song.instruments[0].name == "Kick 1");
    CHECK(song.instruments[1] == songWithTwoSounds().instruments[1]);
    REQUIRE(song.savedSounds.size() == 1);
    CHECK(song.savedSounds[0] == song.instruments[0]);

    REQUIRE(editor.apply(setInstrumentControl(first, "decay", 500.0)).ok());
    CHECK(editor.song().savedSounds == song.savedSounds);
}

TEST_CASE("a sound is saved without the colour of its number, because its file would not keep it")
{
    Editor editor{songWithTwoSounds()};
    const Song song = after(editor, saveSound(second, "Bass"));
    CHECK(song.instruments[1].colour.has_value());
    CHECK_FALSE(song.savedSounds.at(0).colour.has_value());
    CHECK(song.savedSounds.at(0).controls == song.instruments[1].controls);
}

TEST_CASE("a sound from elsewhere goes to the end under its own name, and no instrument changes")
{
    Editor editor{songWithTwoSounds()};
    REQUIRE(editor.apply(saveSound(first, "Kick 1")).ok());
    const Instrument snare{
        .name = "Snare", .isDrum = true, .controls = {{"decay", 80.0}}, .colour = OwnColour{0x37, 0xc9, 0x71}};
    const Song before = editor.song();
    const Song song = after(editor, addSavedSound(snare));
    CHECK(namesIn(song) == std::vector<std::string>{"Kick 1", "Snare"});
    CHECK(song.savedSounds[1].isDrum);
    CHECK(song.savedSounds[1].controls == snare.controls);
    CHECK_FALSE(song.savedSounds[1].colour.has_value());
    CHECK(song.savedSounds[1].sound != snare.sound);
    CHECK(song.instruments == before.instruments);
}

TEST_CASE("new sounds go to the end, and one that is saved over keeps its place")
{
    Editor editor{songWithTwoSounds()};
    for (const char* name : {"Kick 1", "Another", "Kick 2"})
        after(editor, saveSound(first, name));
    CHECK(namesIn(editor.song()) == std::vector<std::string>{"Kick 1", "Another", "Kick 2"});

    const Song song = after(editor, saveSoundOver("Another", second, "Another"));
    CHECK(namesIn(song) == std::vector<std::string>{"Kick 1", "Another", "Kick 2"});
    CHECK(song.savedSounds[1].controls == song.instruments[1].controls);
    CHECK(song.instruments[1].name == "Another");
    CHECK(song.instruments[0].name == "Kick 2");

    CHECK(namesIn(after(editor, saveSoundOver("Another", second, "ANOTHER")))
        == std::vector<std::string>{"Kick 1", "ANOTHER", "Kick 2"});
}

TEST_CASE("each saved sound can be told from every other, and stays the same one with another name or other settings")
{
    Editor editor{songWithTwoSounds()};
    for (const char* name : {"Kick 1", "Kick 2"})
        REQUIRE(editor.apply(saveSound(first, name)).ok());
    const Identity one = editor.song().savedSounds[0].sound;
    const Identity two = editor.song().savedSounds[1].sound;
    CHECK(one != two);
    CHECK(one != editor.song().instruments[0].sound);
    CHECK(two != editor.song().instruments[0].sound);

    REQUIRE(editor.apply(saveSoundOver("Kick 1", second, "Bass")).ok());
    REQUIRE(editor.apply(renameSavedSound("Bass", "Low")).ok());
    CHECK(editor.song().savedSounds[0].sound == one);
    CHECK(editor.song().savedSounds[1].sound == two);
}

TEST_CASE("renaming and deleting a saved sound changes no instrument")
{
    Editor editor{songWithTwoSounds()};
    REQUIRE(editor.apply(saveSound(first, "Kick 1")).ok());
    REQUIRE(editor.apply(saveSound(second, "Bass")).ok());
    const auto instruments = editor.song().instruments;

    CHECK(namesIn(after(editor, renameSavedSound("Kick 1", "Thump"))) == std::vector<std::string>{"Thump", "Bass"});
    CHECK(editor.song().savedSounds[0].controls == instruments[0].controls);
    CHECK(namesIn(after(editor, removeSavedSound("Thump"))) == std::vector<std::string>{"Bass"});
    CHECK(editor.song().instruments == instruments);
}

TEST_CASE("Undo brings back a version that was saved over or deleted")
{
    Editor editor{songWithTwoSounds()};
    REQUIRE(editor.apply(saveSound(first, "Kick 1")).ok());
    const auto old = editor.song().savedSounds;
    REQUIRE(editor.apply(setInstrumentControl(first, "decay", 500.0)).ok());
    REQUIRE(editor.apply(saveSoundOver("Kick 1", first, "Kick 1")).ok());
    CHECK_FALSE(editor.song().savedSounds == old);
    REQUIRE(editor.undo().has_value());
    CHECK(editor.song().savedSounds == old);
    CHECK(editor.song().instruments[0].controls.at("decay") == ControlValue{500.0});

    REQUIRE(editor.apply(removeSavedSound("Kick 1")).ok());
    REQUIRE(editor.undo().has_value());
    CHECK(editor.song().savedSounds == old);
}

TEST_CASE("saving the same sound again changes nothing and adds no step")
{
    Editor editor{songWithTwoSounds()};
    REQUIRE(editor.apply(saveSound(first, "Kick 1")).ok());
    const auto step = editor.undoStepNumber();
    REQUIRE(editor.apply(saveSoundOver("Kick 1", first, "Kick 1")).ok());
    CHECK(editor.undoStepNumber() == step);
}

TEST_CASE("a name that is taken, a sound that is gone and an instrument that is not there are refused")
{
    Editor editor{songWithTwoSounds()};
    REQUIRE(editor.apply(saveSound(first, "Kick 1")).ok());
    REQUIRE(editor.apply(saveSound(second, "Bass")).ok());
    checkRefused(editor, saveSound(second, "Kick 1"), isTaken);
    checkRefused(editor, addSavedSound({.name = "Kick 1", .controls = {}}), isTaken);
    checkRefused(editor, saveSoundOver("Bass", second, "Kick 1"), isTaken);
    checkRefused(editor, renameSavedSound("Bass", "Kick 1"), isTaken);
    checkRefused(editor, saveSoundOver("Gone", second, "Bass"), isGone);
    checkRefused(editor, renameSavedSound("Gone", "Other"), isGone);
    checkRefused(editor, removeSavedSound("Gone"), isGone);
    checkRefused(editor, saveSound(InstrumentNumber{3}, "Other"), "There is no such instrument.");
    checkRefused(editor, saveSoundOver("Bass", InstrumentNumber{3}, "Bass"), "There is no such instrument.");
    const std::string tooLong(longestInstrumentName + 1, 'a');
    CHECK_FALSE(editor.check(saveSound(first, tooLong)).ok());
    CHECK_FALSE(editor.check(renameSavedSound("Bass", tooLong)).ok());
}

TEST_CASE("a song with 200 saved sounds takes no more, but each can be saved over, renamed and deleted")
{
    Song full = songWithTwoSounds();
    for (int count = 0; count < mostSavedSounds; ++count)
        full.savedSounds.push_back({.name = "Sound " + std::to_string(count), .controls = {}});
    Editor editor{full};
    checkRefused(editor, saveSound(first, "Kick 1"),
        "This song already has 200 saved sounds, and no room for more. Delete one first.");
    checkRefused(editor, addSavedSound({.name = "Snare", .controls = {}}),
        "This song already has 200 saved sounds, and no room for more. Delete one first.");
    CHECK(editor.song() == full);
    after(editor, saveSoundOver("Sound 7", first, "Sound 7"));
    after(editor, renameSavedSound("Sound 8", "Other"));
    after(editor, removeSavedSound("Other"));
    after(editor, saveSound(first, "Kick 1"));
    CHECK(editor.song().savedSounds.size() == mostSavedSounds);
}

TEST_CASE("two names that differ only in capital letters stay two sounds")
{
    Song song = songWithTwoSounds();
    song.savedSounds = {{.name = "Bass", .controls = {}}, {.name = "bass", .controls = {}}};
    Editor editor{song};
    CHECK(namesIn(after(editor, saveSoundOver("bass", second, "bass"))) == std::vector<std::string>{"Bass", "bass"});
    CHECK(editor.song().savedSounds[0] == song.savedSounds[0]);
    CHECK(namesIn(after(editor, removeSavedSound("Bass"))) == std::vector<std::string>{"bass"});
}
