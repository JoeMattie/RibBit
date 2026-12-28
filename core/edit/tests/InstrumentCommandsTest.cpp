#include "core/edit/InstrumentCommands.h"
#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"

#include <doctest/doctest.h>

#include <limits>

using namespace iconsequence;

namespace {

const Instrument kick{.name = "Kick", .isDrum = true, .controls = {{"decay", 120.0}}};
const Instrument bass{.name = "Bass", .isDrum = false, .controls = {}};

Editor withThreeInstruments()
{
    Song song = makeNewSong();
    song.instruments.push_back(kick);
    song.instruments.push_back(bass);
    return Editor{song};
}

void checkRefused(Editor& editor, const Command& command)
{
    const auto before = editor.snapshot();
    const Status status = editor.apply(command);
    REQUIRE_FALSE(status.ok());
    CHECK(status.error().kind == ErrorKind::refused);
    CHECK_FALSE(status.error().message.empty());
    CHECK(editor.snapshot() == before);
}

} // namespace

TEST_CASE("a new instrument gets the next number")
{
    Editor editor;
    REQUIRE(editor.apply(addInstrument(kick)).ok());
    REQUIRE(editor.apply(addInstrument(bass)).ok());
    CHECK(*editor.song().findInstrument(InstrumentNumber{2}) == kick);
    CHECK(*editor.song().findInstrument(InstrumentNumber{3}) == bass);
}

TEST_CASE("a song holds 99 instruments at most")
{
    Song song = makeNewSong();
    song.instruments.resize(98);
    Editor editor{song};
    REQUIRE(editor.apply(addInstrument(kick)).ok());
    checkRefused(editor, addInstrument(bass));
}

TEST_CASE("an instrument can be renamed, replaced and adjusted without touching the others")
{
    Editor editor = withThreeInstruments();
    const InstrumentNumber second{2};
    REQUIRE(editor.apply(renameInstrument(second, "Thump")).ok());
    CHECK(editor.song().findInstrument(second)->name == "Thump");
    CHECK(editor.song().findInstrument(second)->isDrum);
    REQUIRE(editor.apply(setInstrumentControl(second, "decay", 80.5)).ok());
    REQUIRE(editor.apply(setInstrumentControl(second, "tune", -12)).ok());
    REQUIRE(editor.apply(setInstrumentControl(second, "waveform", "square")).ok());
    CHECK(editor.song().findInstrument(second)->controls
        == std::map<std::string, ControlValue>{{"decay", 80.5}, {"tune", -12.0}, {"waveform", "square"}});
    REQUIRE(editor.apply(replaceInstrument(second, bass)).ok());
    CHECK(*editor.song().findInstrument(second) == bass);

    CHECK(*editor.song().findInstrument(InstrumentNumber{1}) == makeNewSong().instruments.at(0));
    CHECK(*editor.song().findInstrument(InstrumentNumber{3}) == bass);
    while (editor.undo()) {}
    CHECK(editor.song() == withThreeInstruments().song());
}

TEST_CASE("one oscillator gets other settings, and the sound stays the same one")
{
    Editor editor = withThreeInstruments();
    const InstrumentNumber second{2};
    const Identity sound = editor.song().findInstrument(second)->sound;
    REQUIRE(editor.apply(setOscillator(second, 0, {{"tune", 1.0}})).ok());
    REQUIRE(editor.apply(setOscillator(second, 3, {{"tune", 4.0}})).ok());
    const Instrument* changed = editor.song().findInstrument(second);
    CHECK(changed->controls == ControlValues{{"tune", 1.0}});
    CHECK(changed->otherOscillators == std::array<ControlValues, 3>{{{}, {}, {{"tune", 4.0}}}});
    CHECK(changed->sound == sound);
    checkRefused(editor, setOscillator(InstrumentNumber{4}, 0, {}));
    editor.undo();
    CHECK_FALSE(hasOtherOscillators(*editor.song().findInstrument(second)));
}

TEST_CASE("an instrument that is replaced or added is a new sound, and one that is adjusted is still the same")
{
    const InstrumentNumber second{2};
    Editor editor = withThreeInstruments();
    const auto sound = [&] { return editor.song().findInstrument(second)->sound; };
    const Identity first = sound();
    REQUIRE(editor.apply(setInstrumentControl(second, "decay", 80.5)).ok());
    REQUIRE(editor.apply(renameInstrument(second, "Thump")).ok());
    REQUIRE(editor.apply(setInstrumentDrum(second, false)).ok());
    CHECK(sound() == first);

    const Command load = replaceInstrument(second, bass);
    REQUIRE(editor.apply(load).ok());
    const Identity loaded = sound();
    CHECK(loaded != first);
    CHECK(loaded != bass.sound);
    REQUIRE(editor.apply(setInstrumentControl(second, "decay", 5.0)).ok());
    REQUIRE(editor.apply(load).ok());
    CHECK(sound() != loaded);

    editor.undo();
    CHECK(sound() == loaded);
    editor.undo();
    editor.undo();
    CHECK(sound() == first);
    editor.redo();
    CHECK(sound() == loaded);

    REQUIRE(editor.apply(addInstrument(*editor.song().findInstrument(second))).ok());
    CHECK(editor.song().instruments.back() == *editor.song().findInstrument(second));
    CHECK(editor.song().instruments.back().sound != loaded);
}

TEST_CASE("another sound takes over the colour of the instrument's number")
{
    Song song = withThreeInstruments().song();
    const OwnColour green{55, 201, 113};
    song.instruments[1].colour = green;
    Editor editor(song);
    REQUIRE(editor.apply(replaceInstrument(InstrumentNumber{2}, bass)).ok());
    CHECK(editor.song().instruments[1].name == bass.name);
    CHECK(editor.song().instruments[1].colour == green);
}

TEST_CASE("the colour of a number can be chosen and taken away again, each as one undo step")
{
    const InstrumentNumber second{2};
    const OwnColour green{55, 201, 113};
    Editor editor = withThreeInstruments();
    const auto before = editor.snapshot();
    REQUIRE(editor.apply(setInstrumentColour(second, green)).ok());
    Song expected = withThreeInstruments().song();
    expected.instruments[1].colour = green;
    CHECK(editor.song() == expected);

    REQUIRE(editor.apply(setInstrumentColour(second, std::nullopt)).ok());
    CHECK(editor.song() == *before);
    editor.undo();
    CHECK(editor.song() == expected);
    editor.undo();
    CHECK(editor.snapshot() == before);
    CHECK_FALSE(editor.canUndo());
}

TEST_CASE("a copy of an instrument does not take its colour along")
{
    Editor editor = withThreeInstruments();
    REQUIRE(editor.apply(setInstrumentColour(InstrumentNumber{2}, OwnColour{55, 201, 113})).ok());
    REQUIRE(editor.apply(addInstrument(editor.song().instruments[1])).ok());
    CHECK(editor.song().instruments.back() == kick);
}

TEST_CASE("an instrument that is replaced by an equal one is a new sound too, with an undo step")
{
    const InstrumentNumber second{2};
    Editor editor = withThreeInstruments();
    const Identity first = editor.song().findInstrument(second)->sound;
    REQUIRE(editor.apply(replaceInstrument(second, *editor.song().findInstrument(second))).ok());
    CHECK(editor.song() == withThreeInstruments().song());
    CHECK(editor.song().findInstrument(second)->sound != first);
    REQUIRE(editor.canUndo());
    editor.undo();
    CHECK(editor.song().findInstrument(second)->sound == first);
}

TEST_CASE("the drum mark can be set on its own, and undone on its own")
{
    Editor editor = withThreeInstruments();
    const InstrumentNumber second{2};
    REQUIRE(editor.apply(setInstrumentDrum(second, false)).ok());
    Instrument expected = kick;
    expected.isDrum = false;
    CHECK(*editor.song().findInstrument(second) == expected);
    CHECK(editor.undo()->label == "Drum mark");
    CHECK(*editor.song().findInstrument(second) == kick);
}

TEST_CASE("only the last instrument can be removed, and never the only one")
{
    Editor editor = withThreeInstruments();
    checkRefused(editor, removeInstrument(InstrumentNumber{1}));
    checkRefused(editor, removeInstrument(InstrumentNumber{2}));
    checkRefused(editor, removeInstrument(InstrumentNumber{4}));
    REQUIRE(editor.apply(removeInstrument(InstrumentNumber{3})).ok());
    REQUIRE(editor.apply(removeInstrument(InstrumentNumber{2})).ok());
    checkRefused(editor, removeInstrument(InstrumentNumber{1}));
}

TEST_CASE("notes of a removed instrument stay in the song")
{
    Editor editor = withThreeInstruments();
    const Note note{.pitch = Pitch{40}, .instrument = InstrumentNumber{3}};
    REQUIRE(editor.apply(setSlot(0, {0, 0}, note)).ok());
    REQUIRE(editor.apply(removeInstrument(InstrumentNumber{3})).ok());
    CHECK(slotAt(editor.song(), editor.song().order.at(0), {0, 0}) == Slot{note});
}

TEST_CASE("an instrument that does not exist cannot be changed")
{
    Editor editor;
    const InstrumentNumber missing{2};
    checkRefused(editor, renameInstrument(missing, "Lead"));
    checkRefused(editor, replaceInstrument(missing, kick));
    checkRefused(editor, setInstrumentColour(missing, OwnColour{55, 201, 113}));
    checkRefused(editor, setInstrumentDrum(missing, true));
    checkRefused(editor, setInstrumentControl(missing, "decay", 1.0));
}

TEST_CASE("changing one setting keeps the ones that this version does not know")
{
    Song song = makeNewSong();
    song.instruments.at(0).synthVersion = SynthVersion{7};
    song.instruments.at(0).controls = {{"steps", UnknownValue{"[1, 2.50]"}}, {"waveform", "from_the_future"}};
    Editor editor{song};
    REQUIRE(editor.apply(setInstrumentControl(InstrumentNumber{1}, "decay", 5.0)).ok());
    REQUIRE(editor.apply(renameInstrument(InstrumentNumber{1}, "Lead")).ok());
    song.instruments.at(0).controls["decay"] = 5.0;
    song.instruments.at(0).name = "Lead";
    CHECK(editor.song() == song);
}

TEST_CASE("a setting that is not a number is refused")
{
    Editor editor;
    for (const double value : {std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity()}) {
        const Instrument broken{.name = "Broken", .isDrum = false, .controls = {{"decay", value}}};
        checkRefused(editor, setInstrumentControl(InstrumentNumber{1}, "decay", value));
        checkRefused(editor, addInstrument(broken));
        checkRefused(editor, replaceInstrument(InstrumentNumber{1}, broken));
    }
}
