#include "SynthRig.h"
#include "synth/SongSounds.h"

using namespace iconsequence;
using test::SynthRig;

namespace {

const InstrumentNumber first{1};

Instrument named(const char* name)
{
    return {.name = name, .isDrum = false, .controls = {}};
}

// A song with one instrument, which is "Plain", and these saved sounds.
struct SongRig : SynthRig {
    explicit SongRig(const std::vector<const char*>& names = {})
    {
        auto song = app.editor.song();
        for (const auto* name : names)
            song.savedSounds.push_back(named(name));
        REQUIRE(app.workspace.openSong(std::move(song)));
    }

    juce::String saved() const
    {
        juce::StringArray names;
        for (const auto& saved : songSounds.all())
            names.add(juce::String::fromUTF8(saved.name.c_str()));
        return names.joinIntoString(", ");
    }

    SongSounds songSounds{app};
};

// The name for one more sound in a song with these saved sounds. Each rig is large. On the stack, the compiler would put
// those of all calls into the test function.
juce::String suggested(const std::vector<const char*>& saved, const std::string& sound, bool fromDefaults)
{
    return std::make_unique<SongRig>(saved)->songSounds.suggestName(sound, fromDefaults);
}

} // namespace

TEST_CASE("a sound from Defaults gets the next free number in the song, and any other keeps its name while it is free")
{
    CHECK(suggested({}, "Kick", true) == "Kick 1");
    CHECK(suggested({"Kick 1"}, "Kick", true) == "Kick 2");
    CHECK(suggested({"kick 1", "KICK 2"}, "Kick", true) == "Kick 3");
    CHECK(suggested({"Kick 2"}, "Kick", true) == "Kick 1");
    CHECK(suggested({"Kick"}, "Kick", true) == "Kick 1");

    CHECK(suggested({}, "Night bus", false) == "Night bus");
    CHECK(suggested({"night BUS"}, "Night bus", false) == "Night bus 2");
    CHECK(suggested({"Kick 1", "Kick 2"}, "Kick 1", false) == "Kick 3");
    const std::string longest(PresetList::longestName, 'x');
    CHECK(suggested({longest.c_str()}, longest, false).length() == PresetList::longestName);
}

TEST_CASE("saving into the song is one Undo step, and the instrument takes the name")
{
    SongRig rig;
    const auto before = rig.app.editor.song();
    const auto steps = test::undoStepsIn(rig.app.editor);
    REQUIRE(rig.songSounds.save(first, " Plain 1 ").ok());
    CHECK(rig.saved() == "Plain 1");
    CHECK(rig.sound().name == "Plain 1");
    CHECK(test::undoStepsIn(rig.app.editor) == steps + 1);
    CHECK(rig.app.editor.hasUnsavedChanges());
    rig.app.workspace.undo();
    CHECK(rig.app.editor.song() == before);
}

TEST_CASE("the case of the letters does not count when somebody saves or renames")
{
    SongRig rig{{"Bass", "Lead"}};
    CHECK_FALSE(rig.songSounds.save(first, "BASS").ok()); // Nobody has agreed to lose the other one.
    CHECK_FALSE(rig.songSounds.rename("Lead", "bass").ok());
    CHECK(rig.saved() == "Bass, Lead");
    CHECK(rig.sound().name == "Plain");

    REQUIRE(rig.songSounds.find("BASS") != nullptr);
    REQUIRE(rig.songSounds.save(first, "BASS", rig.songSounds.find("BASS")->name).ok());
    CHECK(rig.saved() == "BASS, Lead");
    REQUIRE(rig.songSounds.rename("Lead", "LEAD").ok());
    CHECK(rig.saved() == "BASS, LEAD");
}

TEST_CASE("a letter with an accent has a capital as well")
{
    SongRig rig{{"Caf\xc3\xa9"}};
    CHECK(rig.songSounds.find(juce::String::fromUTF8("CAF\xc3\x89")) != nullptr);
    CHECK(rig.songSounds.find("Cafe") == nullptr);
    CHECK(rig.songSounds.suggestName("CAF\xc3\x89", false) == juce::String::fromUTF8("CAF\xc3\x89 2"));
}

TEST_CASE("of two names that differ only in capital letters, each can stay as it is when somebody renames it")
{
    SongRig rig{{"Bass", "bass"}};
    const auto steps = test::undoStepsIn(rig.app.editor);
    CHECK(rig.songSounds.rename("Bass", "Bass").ok());
    CHECK(rig.songSounds.rename("bass", " bass ").ok());
    CHECK_FALSE(rig.songSounds.rename("bass", "BASS").ok());
    CHECK(rig.saved() == "Bass, bass");
    CHECK(test::undoStepsIn(rig.app.editor) == steps);
}

TEST_CASE("a song with two names that differ only in capital letters keeps both")
{
    SongRig rig{{"Bass", "bass"}};
    CHECK(rig.songSounds.find("bass") == &rig.songSounds.all()[1]);
    CHECK(rig.songSounds.find("BASS") == &rig.songSounds.all()[0]);

    REQUIRE(rig.songSounds.save(first, "bass", "bass").ok());
    CHECK(rig.saved() == "Bass, bass");
    CHECK(rig.songSounds.all()[0] == named("Bass"));
    CHECK_FALSE(rig.songSounds.rename("bass", "BASS").ok());
    REQUIRE(rig.songSounds.rename("bass", "Low").ok());
    CHECK(rig.saved() == "Bass, Low");
}

TEST_CASE("a sound is not saved over when it is not the one that the person has seen")
{
    SongRig rig{{"Bass"}};
    REQUIRE(rig.songSounds.remove("Bass").ok());
    const auto refused = rig.songSounds.save(first, "Bass", "Bass");
    REQUIRE_FALSE(refused.ok());
    CHECK(refused.error().message == "The sounds of this song have changed just now. Look at the name again.");
    rig.app.workspace.undo();
    CHECK_FALSE(rig.songSounds.save(first, "Bass").ok());
    CHECK(rig.saved() == "Bass");
}

TEST_CASE("deleting a saved sound changes no instrument, and Undo brings it back")
{
    SongRig rig;
    REQUIRE(rig.songSounds.save(first, "Plain 1").ok());
    const auto instruments = rig.app.editor.song().instruments;
    REQUIRE(rig.songSounds.remove("Plain 1").ok());
    CHECK(rig.saved().isEmpty());
    CHECK(rig.app.editor.song().instruments == instruments);
    CHECK_FALSE(rig.songSounds.remove("Plain 1").ok());
    rig.app.workspace.undo();
    CHECK(rig.saved() == "Plain 1");
}

TEST_CASE("a full list says so to whoever asked, and nothing changes")
{
    SongRig rig;
    auto song = rig.app.editor.song();
    for (int count = 0; count < mostSavedSounds; ++count)
        song.savedSounds.push_back({.name = "Sound " + std::to_string(count), .controls = {}});
    REQUIRE(rig.app.workspace.openSong(song));
    const auto full = rig.songSounds.save(first, "One more");
    REQUIRE_FALSE(full.ok());
    CHECK(full.error().message == "This song already has 200 saved sounds, and no room for more. Delete one first.");
    CHECK(rig.app.editor.song() == song);
    CHECK_FALSE(rig.app.editor.canUndo());
}
