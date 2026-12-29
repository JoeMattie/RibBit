// Which sound an instrument belongs to after its song was saved and opened again. The file says it, so nobody has to
// guess it from names and settings, and Save writes over that sound without a question.

#include "SynthRig.h"
#include "core/edit/InstrumentCommands.h"
#include "files/SynthRules.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "synth/ToText.h"

using namespace iconsequence;
using test::SynthRig;

namespace {
Instrument tuned(const std::string& name, double tune)
{
    return {.name = name, .controls = {{"tune", tune}}};
}

const SoundRules& rules()
{
    static const auto ofSmallTable = soundRulesOf(test::smallTable());
    return ofSmallTable;
}

const SoundFolder drums{SoundFolder::Kind::own, "Drums"};
const InstrumentNumber first{1}, second{2}, third{3};

// The person's own Snare in Drums (tune 1), and a song with one instrument.
struct OriginRig : SynthRig {
    explicit OriginRig(const std::vector<Instrument>& savedInSong = {})
    {
        REQUIRE(own.save({tuned("Snare", 1), "Drums"}).ok());
        auto song = makeNewSong();
        song.savedSounds = savedInSong;
        REQUIRE(app.workspace.openSong(std::move(song)).ok());
        openPage(SynthPage::Shows::sounds);
        settle();
    }

    void choose(const std::string& name, const SoundFolder& folder)
    {
        const auto sounds = presets.allNamed(name);
        const auto found = std::ranges::find(sounds, folder, &PresetList::Entry::folder);
        REQUIRE(found != sounds.end());
        instrument.load(Instrument{*found->sound}, found->id);
        settle();
    }
    void openSlot(InstrumentNumber number)
    {
        app.workspace.setInstrument(number);
        settle();
    }

    // What the file of the song has in it right now.
    std::string file() const { return songToText(*app.desk.asWritten(app.editor.snapshot()), rules()).value(); }
    // As after the app was closed and started again.
    void open(const std::string& text)
    {
        REQUIRE(app.workspace.openSong(songFromText(text, rules()).value().song).ok());
        settle();
    }
    void saveAndOpen() { open(file()); }

    // Not in its sound, so only the song will have it.
    void change(double tune)
    {
        instrument.set(test::smallTableControl("tune"), tune);
        settle();
    }
    bool notesState() const { return file().find("\"state\"") != std::string::npos; }

    // Whether it has asked for a name.
    bool changeAndSave(double tune)
    {
        change(tune);
        auto hasAsked = false;
        instrument.save([&hasAsked](const auto& answer) { hasAsked = answer.onlyWhenAsked.has_value(); });
        settle();
        return hasAsked;
    }

    static std::string listed(const std::vector<std::pair<std::string, Instrument>>& sounds)
    {
        juce::StringArray all;
        for (const auto& [folder, sound] : sounds) {
            const auto tune = sound.controls.find("tune");
            all.add(toText(sound.name + folder) + " " +
                    juce::String(tune == sound.controls.end() ? 0 : std::get<double>(tune->second)));
        }
        all.sort(false);
        return all.joinIntoString(", ").toStdString();
    }
    // Such as "Snare in Drums 1, Snare in Pads 1".
    std::string kept() const
    {
        std::vector<std::pair<std::string, Instrument>> sounds;
        for (const auto& preset : own.all())
            sounds.emplace_back(" in " + preset.folder, preset.sound);
        return listed(sounds);
    }
    std::string keptInSong() const
    {
        std::vector<std::pair<std::string, Instrument>> sounds;
        for (const auto& sound : app.editor.song().savedSounds)
            sounds.emplace_back("", sound);
        return listed(sounds);
    }
};
} // namespace

TEST_CASE("after a song was opened again, Save writes over the own sound that the file names, and not over a twin")
{
    OriginRig rig{{tuned("Snare", 1)}}; // Names and settings tell nothing about which one it is.
    rig.choose("Snare", drums);
    rig.saveAndOpen();
    CHECK(rig.instrument.preset()->folder == drums);
    CHECK_FALSE(rig.changeAndSave(5));
    CHECK(rig.kept() == "Snare in Drums 5");
    CHECK(rig.keptInSong() == "Snare 1");
}

TEST_CASE("after a song was opened again, an instrument with a sound of the song still belongs to that one")
{
    OriginRig rig{{tuned("Snare", 1)}};
    rig.choose("Snare", {SoundFolder::Kind::song});
    rig.instrument.addCopy(); // It belongs to the same one.
    rig.settle();
    rig.openSlot(first);
    rig.choose("Snare", drums);
    rig.saveAndOpen();
    rig.openSlot(second);
    CHECK_FALSE(rig.changeAndSave(5));
    CHECK(rig.kept() == "Snare in Drums 1");
    CHECK(rig.keptInSong() == "Snare 5");
    rig.openSlot(first);
    CHECK_FALSE(rig.changeAndSave(6));
    CHECK(rig.kept() == "Snare in Drums 6");
    CHECK(rig.keptInSong() == "Snare 5");
}

TEST_CASE("the file has the name that a sound got after somebody chose it, and no folder")
{
    OriginRig rig;
    rig.choose("Snare", drums);
    SUBCASE("renamed")
    {
        REQUIRE(rig.instrument.renamePreset("Crack").ok());
    }
    SUBCASE("moved, with another name")
    {
        REQUIRE(rig.own.makeFolder("Pads").ok());
        REQUIRE(rig.instrument.movePreset(rig.presets.ownNumber({"Snare", "Drums"}), {"Crack", "Pads"}).ok());
    }
    REQUIRE(rig.own.save({tuned("Snare", 1), "Drums"}).ok()); // Another one has the old name now.
    rig.settle();
    const auto file = rig.file();
    CHECK(file.find("\"Crack\"") != std::string::npos);
    CHECK(file.find("Pads") == std::string::npos);
    CHECK(file.find("Drums") == std::string::npos);
    rig.open(file);
    CHECK(rig.instrument.preset()->sound->name == "Crack");
    CHECK_FALSE(rig.changeAndSave(5));
    CHECK(rig.kept().find("Crack") != std::string::npos);
    CHECK(rig.kept().ends_with("Snare in Drums 1"));
    CHECK(rig.presets.allNamed("Crack").front().sound->controls.at("tune") == ControlValue{5.0});
}

TEST_CASE("an instrument whose sound is gone belongs to none, and never to another one with the name")
{
    OriginRig rig{{tuned("Snare", 1), tuned("Zap", 2)}};
    rig.choose("Snare", drums);
    rig.instrument.addCopy();
    REQUIRE(rig.app.workspace.change(addInstrument(tuned("Zap", 0))));
    rig.openSlot(third);
    rig.choose("Zap", {SoundFolder::Kind::song}); // So the file says something about all of them.
    rig.openSlot(second);
    SUBCASE("deleted before the song was saved")
    {
        REQUIRE(rig.instrument.deletePreset().ok());
        rig.settle();
        rig.saveAndOpen();
    }
    SUBCASE("deleted while the song was closed")
    {
        const auto file = rig.file();
        REQUIRE(rig.own.remove({"Snare", "Drums"}).ok());
        rig.open(file);
    }
    rig.openSlot(second);
    CHECK_FALSE(rig.instrument.preset());
    rig.instrument.set(test::smallTableControl("tune"), 3);
    REQUIRE(rig.instrument.saveAs("Snare", drums).ok()); // Made here, so it is not the old one.
    rig.settle();
    rig.openSlot(first);
    CHECK_FALSE(rig.instrument.preset());
    CHECK_FALSE(rig.changeAndSave(5));
    CHECK(rig.kept() == "Snare in Drums 3");
    CHECK(rig.keptInSong() == "Snare 1, Snare 2 5, Zap 2"); // Under a free name.
}

TEST_CASE("a sound that the app reads later than the song is still the one that the file names")
{
    OriginRig rig;
    rig.choose("Snare", drums);
    const auto file = rig.file();
    REQUIRE(rig.own.remove({"Snare", "Drums"}).ok());
    rig.open(file);
    REQUIRE_FALSE(rig.instrument.preset());
    CHECK(rig.file() == file); // On the way over a computer that does not have the sound, nothing is lost.
    REQUIRE(rig.own.save({tuned("Snare", 1), "Drums"}).ok());
    rig.own.changes.sendChangeMessage(); // As when the files have been read.
    rig.settle();
    CHECK(rig.instrument.preset());
    CHECK_FALSE(rig.changeAndSave(5));
    CHECK(rig.kept() == "Snare in Drums 5");
}

TEST_CASE("of two own sounds with the name in the file, the one with the settings is shown, and Save asks")
{
    OriginRig rig;
    rig.choose("Snare", drums);
    const auto file = rig.file();
    SUBCASE("only one has them")
    {
        REQUIRE(rig.own.save({tuned("Snare", 2), "Bass"}).ok()); // Before Drums in the list.
        rig.open(file);
        CHECK(rig.instrument.preset()->folder == drums);
        CHECK(rig.changeAndSave(5));
        CHECK(rig.kept() == "Snare in Bass 2, Snare in Drums 1");
    }
    SUBCASE("both have them")
    {
        REQUIRE(rig.own.save({tuned("Snare", 1), "Bass"}).ok());
        rig.open(file);
        CHECK(rig.changeAndSave(5));
        CHECK(rig.kept() == "Snare in Bass 1, Snare in Drums 1");
    }
    SUBCASE("none has them")
    {
        rig.change(7);
        const auto changed = rig.file();
        REQUIRE(rig.own.save({tuned("Snare", 2), "Bass"}).ok());
        rig.open(changed);
        CHECK(rig.changeAndSave(5));
        CHECK(rig.kept() == "Snare in Bass 2, Snare in Drums 1");
    }
}

TEST_CASE("Save asks when the sound of the song has changed, and another one with the name has the older settings")
{
    OriginRig rig;
    REQUIRE(rig.own.save({tuned("Snare", 1), "Pads"}).ok());
    rig.choose("Snare", drums);
    const auto file = rig.file();
    const auto inPads = [&rig] {
        const auto found = std::ranges::find(rig.own.all(), "Pads", &OwnPreset::folder);
        REQUIRE(found != rig.own.all().end());
        return soundToText(found->sound, rules()).value(); // As in its file.
    };
    const auto before = inPads();
    // While the song is closed, somebody saves the one in Drums from another song.
    REQUIRE(rig.own.replace(rig.presets.ownNumber({"Snare", "Drums"}), {tuned("Snare", 4), "Drums"}).ok());
    rig.open(file);
    CHECK(rig.changeAndSave(5));
    CHECK(inPads() == before);
    CHECK(rig.kept() == "Snare in Drums 4, Snare in Pads 1");
}

TEST_CASE("a sound that went into another folder while its song was closed is found without a question")
{
    OriginRig rig;
    rig.choose("Snare", drums);
    const auto file = rig.file();
    REQUIRE(rig.own.makeFolder("Pads").ok());
    REQUIRE(rig.own.move(rig.presets.ownNumber({"Snare", "Drums"}), {"Snare", "Pads"}).ok());
    rig.open(file);
    CHECK_FALSE(rig.changeAndSave(5));
    CHECK(rig.kept() == "Snare in Pads 5");
}

TEST_CASE("when the own sound has changed since the song was saved, Save asks")
{
    OriginRig rig;
    rig.choose("Snare", drums);
    const auto file = rig.file();
    REQUIRE(rig.own.replace(rig.presets.ownNumber({"Snare", "Drums"}), {tuned("Snare", 4), "Drums"}).ok());
    rig.open(file);
    CHECK(rig.changeAndSave(5));
    CHECK(rig.kept() == "Snare in Drums 4");
}

TEST_CASE("a changed instrument, saved only in its song, writes over its sound without a question on another day")
{
    OriginRig rig{{tuned("Snare", 1)}};
    SUBCASE("an own sound")
    {
        rig.choose("Snare", drums);
        rig.change(3);
        rig.saveAndOpen();
        rig.saveAndOpen(); // On the next day too, when nothing was saved into the sound.
        CHECK(rig.notesState());
        CHECK_FALSE(rig.changeAndSave(5));
        CHECK(rig.kept() == "Snare in Drums 5");
        CHECK(rig.keptInSong() == "Snare 1");
    }
    SUBCASE("a sound of the song")
    {
        rig.choose("Snare", {SoundFolder::Kind::song});
        rig.change(3);
        rig.saveAndOpen();
        CHECK_FALSE(rig.changeAndSave(5));
        CHECK(rig.kept() == "Snare in Drums 1");
        CHECK(rig.keptInSong() == "Snare 5");
    }
    SUBCASE("after a Save into the sound")
    {
        rig.choose("Snare", drums);
        CHECK_FALSE(rig.changeAndSave(2));
        rig.change(3);
        rig.saveAndOpen();
        CHECK_FALSE(rig.changeAndSave(5));
        CHECK(rig.kept() == "Snare in Drums 5");
    }
    SUBCASE("with a setting that only a newer version knows")
    {
        auto newer = tuned("Later", 1);
        newer.controls.emplace("from_later", UnknownValue{"[1]"});
        REQUIRE(rig.own.save({newer, "Drums"}).ok());
        rig.settle();
        rig.choose("Later", drums);
        rig.saveAndOpen();
        CHECK_FALSE(rig.notesState());
        CHECK_FALSE(rig.changeAndSave(5));
        CHECK(rig.kept() == "Later in Drums 5, Snare in Drums 1");
    }
}

TEST_CASE("Save asks about a changed instrument when its sound has changed since, or when its song has no state")
{
    OriginRig rig;
    rig.choose("Snare", drums);
    const auto replaceSnare = [&rig](double tune) {
        REQUIRE(rig.own.replace(rig.presets.ownNumber({"Snare", "Drums"}), {tuned("Snare", tune), "Drums"}).ok());
        rig.settle();
    };
    SUBCASE("changed while the song was closed")
    {
        rig.change(3);
        const auto file = rig.file();
        replaceSnare(4);
        rig.open(file);
        CHECK(rig.changeAndSave(5));
        CHECK(rig.kept() == "Snare in Drums 4");
    }
    SUBCASE("changed by another instrument, before the song was saved")
    {
        rig.instrument.addCopy();
        rig.settle();
        rig.openSlot(second);
        CHECK_FALSE(rig.changeAndSave(4));
        rig.openSlot(first);
        rig.change(3);
        CHECK_FALSE(rig.notesState());
        rig.saveAndOpen();
        rig.openSlot(first);
        CHECK(rig.changeAndSave(5));
        CHECK(rig.kept() == "Snare in Drums 4");
    }
    SUBCASE("a song from before")
    {
        rig.change(3);
        auto file = rig.file();
        const auto name = file.find("\"state\"");
        REQUIRE(name != std::string::npos);
        const auto comma = file.rfind(',', name);
        file.erase(comma, file.find_first_of("\r\n}", name) - comma);
        rig.open(file);
        CHECK(rig.changeAndSave(5));
        CHECK(rig.kept() == "Snare in Drums 1");
    }
}

TEST_CASE("the file notes no state while an instrument has the settings of its sound")
{
    OriginRig rig;
    rig.choose("Snare", drums);
    const auto file = rig.file();
    CHECK(file.find("\"formatVersion\": 22,") != std::string::npos);
    CHECK_FALSE(rig.notesState());
    rig.change(3);
    CHECK(rig.notesState());
    CHECK(rig.file().find("\"formatVersion\": 24,") != std::string::npos);
    rig.app.workspace.undo();
    rig.settle();
    CHECK(rig.file() == file);
    CHECK_FALSE(rig.changeAndSave(5));
    CHECK_FALSE(rig.notesState());
}

TEST_CASE("the state goes with the song over a computer that does not have the sound")
{
    OriginRig rig;
    rig.choose("Snare", drums);
    SUBCASE("changed before")
    {
        rig.change(3);
    }
    SUBCASE("changed there") {}
    const auto file = rig.file();
    REQUIRE(rig.own.remove({"Snare", "Drums"}).ok());
    rig.open(file);
    CHECK(rig.file() == file);
    rig.change(4);
    const auto fromThere = rig.file();
    REQUIRE(rig.own.save({tuned("Snare", 1), "Drums"}).ok());
    rig.settle();
    rig.open(fromThere);
    CHECK_FALSE(rig.changeAndSave(5));
    CHECK(rig.kept() == "Snare in Drums 5");
}

TEST_CASE("while several own sounds have the noted name, a song keeps its note until somebody chooses")
{
    OriginRig rig;
    rig.choose("Snare", drums);
    SUBCASE("saved as it was") {}
    SUBCASE("with a change that was saved only in the song")
    {
        rig.change(3);
    }
    const auto file = rig.file();
    REQUIRE(rig.own.save({tuned("Snare", 1), "Pads"}).ok());
    rig.open(file);
    rig.change(4);
    CHECK(rig.changeAndSave(5)); // Nobody answers.
    const auto after = rig.file();
    CHECK(after.find("\"own\"") != std::string::npos);
    CHECK(after.find("\"state\": \"several\"") != std::string::npos);
    SUBCASE("then there is only one again, and nobody knows whether it is the right one")
    {
        REQUIRE(rig.own.remove({"Snare", "Pads"}).ok());
        rig.settle();
        rig.open(after);
        CHECK(rig.changeAndSave(6));
        CHECK(rig.kept() == "Snare in Drums 1");
        rig.choose("Snare", drums);
        CHECK_FALSE(rig.notesState());
        CHECK_FALSE(rig.changeAndSave(6));
    }
    SUBCASE("somebody chooses one of Defaults")
    {
        rig.choose("Low", {});
        CHECK(rig.file().find("\"own\"") == std::string::npos);
        rig.app.workspace.undo();
        rig.settle();
        CHECK(rig.file() == after);
    }
}

TEST_CASE("Save asks when the right one of several own sounds with the name went away while the song was closed")
{
    OriginRig rig;
    rig.choose("Snare", drums);
    auto file = rig.file();
    REQUIRE(rig.own.save({tuned("Snare", 1), "Pads"}).ok());
    rig.settle();
    SUBCASE("saved with a change")
    {
        rig.change(3);
        file = rig.file();
    }
    SUBCASE("saved without one")
    {
        file = rig.file();
    }
    SUBCASE("it had changed before, and nobody chose a sound since")
    {
        REQUIRE(rig.own.replace(rig.presets.ownNumber({"Snare", "Drums"}), {tuned("Snare", 4), "Drums"}).ok());
        rig.open(file);
        file = rig.file();
    }
    REQUIRE(rig.own.remove({"Snare", "Drums"}).ok());
    rig.settle();
    rig.open(file);
    CHECK(rig.changeAndSave(5));
    CHECK(rig.kept() == "Snare in Pads 1");
}

TEST_CASE("a song does not keep the noted name when the sound that it seemed to mean has lost it")
{
    OriginRig rig;
    rig.choose("Snare", drums);
    const auto file = rig.file();
    REQUIRE(rig.own.save({tuned("Snare", 1), "Pads"}).ok());
    rig.open(file);
    REQUIRE(rig.instrument.preset()->folder == drums);
    SUBCASE("renamed")
    {
        REQUIRE(rig.instrument.renamePreset("Crack").ok());
    }
    SUBCASE("deleted")
    {
        REQUIRE(rig.instrument.deletePreset().ok());
    }
    rig.settle();
    rig.saveAndOpen(); // The other Snare would be the only one now.
    CHECK(rig.changeAndSave(5));
    CHECK(rig.kept().ends_with("Snare in Pads 1"));
}

TEST_CASE("Save asks about the own sound that the title names, also when nobody has said where the instrument belongs")
{
    OriginRig rig;
    const SoundFolder pads{SoundFolder::Kind::own, "Pads"};
    std::string name = "Low"; // Defaults have one too.
    REQUIRE(rig.own.save({tuned("Low", 1), "Pads"}).ok());
    SUBCASE("beside one of Defaults") {}
    SUBCASE("beside a second own one")
    {
        name = "Snare";
        REQUIRE(rig.own.save({tuned("Snare", 2), "Pads"}).ok());
    }
    auto song = rig.app.editor.song(); // From before, with a change that was saved only there.
    song.instruments.front() = tuned(name, 3);
    rig.open(songToText(song, rules()).value());
    REQUIRE_FALSE(rig.instrument.preset());
    REQUIRE(rig.shownSoundName() == juce::String{name} + " (changed)");
    const auto before = rig.kept();
    rig.change(5);
    std::optional<OpenInstrument::SaveAnswer> answer;
    rig.instrument.save([&answer](const auto& given) { answer = given; });
    rig.settle();
    REQUIRE(answer);
    REQUIRE(answer->onlyWhenAsked);
    CHECK(answer->onlyWhenAsked->name == name);
    CHECK(answer->onlyWhenAsked->folder == (name == "Low" ? pads : drums));
    CHECK(answer->whyNot.contains(" may be another sound."));
    CHECK(rig.kept() == before);
    CHECK(rig.keptInSong().empty());
}

TEST_CASE("in a song from before, Save asks once for each instrument, and the file then knows it")
{
    OriginRig rig;
    REQUIRE(rig.own.save({tuned("Zap", 2), "Drums"}).ok());
    rig.choose("Snare", drums);
    REQUIRE(rig.app.workspace.change(addInstrument(tuned("Zap", 0))));
    rig.openSlot(second);
    rig.choose("Zap", drums);
    const auto fromBefore = songToText(rig.app.editor.song(), rules()).value();
    REQUIRE(fromBefore.find("\"from\"") == std::string::npos);
    rig.open(fromBefore);
    CHECK(rig.file() == fromBefore); // Nothing is known yet, so the file stays as it is.
    rig.openSlot(first);
    REQUIRE(rig.changeAndSave(5));
    REQUIRE(rig.instrument.saveAs("Snare", drums, rig.presets.soundNamed("Snare", drums)).ok()); // Replace.
    rig.settle();
    CHECK_FALSE(rig.changeAndSave(6));

    rig.saveAndOpen();
    rig.openSlot(first);
    CHECK_FALSE(rig.changeAndSave(7));
    CHECK(rig.kept() == "Snare in Drums 7, Zap in Drums 2");
    rig.openSlot(second);
    CHECK(rig.changeAndSave(8)); // It fits, but nobody has said anything about this one.
    CHECK(rig.kept() == "Snare in Drums 7, Zap in Drums 2");
}

TEST_CASE("an instrument that belongs to none or to Defaults stays that way beside one with an own sound")
{
    OriginRig rig;
    rig.choose("Snare", drums);
    REQUIRE(rig.app.workspace.change(addInstrument(tuned("Low", 0))));
    rig.openSlot(second);
    rig.choose("Low", {});
    const Instrument low{rig.sound()};
    rig.saveAndOpen();
    REQUIRE(rig.own.save({low, "Drums"}).ok()); // It could be this one, by its name and its settings.
    rig.saveAndOpen();
    rig.openSlot(second);
    CHECK(rig.instrument.preset()->isBuiltIn());
    CHECK_FALSE(rig.changeAndSave(5));
    CHECK(rig.presets.soundNamed("Low", drums));
    CHECK(rig.keptInSong() == "Low 1 5");
}

TEST_CASE("Undo brings back the sound that the file named")
{
    OriginRig rig{{tuned("Snare", 1)}};
    rig.choose("Snare", drums);
    const auto file = rig.file();
    rig.open(file);
    rig.choose("Snare", {SoundFolder::Kind::song});
    CHECK(rig.file() != file);
    rig.app.workspace.undo();
    rig.settle();
    CHECK(rig.file() == file);
    rig.app.workspace.redo();
    rig.settle();
    CHECK_FALSE(rig.changeAndSave(5));
    CHECK(rig.kept() == "Snare in Drums 1");
    CHECK(rig.keptInSong() == "Snare 5");
}
