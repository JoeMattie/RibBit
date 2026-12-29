// Sounds that the mouse drags onto a folder of the list, and folders that get another name or are deleted there.

#include "../HiddenWindow.h"
#include "SynthRig.h"
#include "core/edit/InstrumentCommands.h"
#include "files/SynthRules.h"
#include "songfile/format/FileLimits.h"
#include "songfile/format/SongText.h"
#include "synth/ToText.h"

using namespace iconsequence;
using test::SynthRig;

namespace {
Instrument tuned(const char* name, double tune)
{
    return {.name = name, .controls = {{"tune", tune}}};
}

juce::Point<float> middleOf(const juce::Component& component)
{
    return component.getLocalBounds().getCentre().toFloat();
}

// The list on "Kick" from Drums, which has two sounds. Bass has another Kick, and Pads nothing.
struct FoldersOnPage : SynthRig {
    FoldersOnPage()
    {
        REQUIRE(own.makeFolder("Pads"));
        REQUIRE(own.save({tuned("Kick", 1), "Drums"}));
        REQUIRE(own.save({tuned("Snare", 2), "Drums"}));
        REQUIRE(own.save({tuned("Kick", 3), "Bass"}));
        instrument.load(tuned("Kick", 1), number({"Kick", "Drums"}));
        openPage(SynthPage::Shows::sounds);
        settle();
        window.emplace(*page);
    }

    OwnPresetNumber number(const OwnPresetId& id) const { return presets.ownNumber(id); }

    // Such as "Kick in Bass 3".
    juce::String kept() const
    {
        juce::StringArray all;
        for (const auto& preset : own.all())
            all.add(toText(preset.sound.name) + " in " + shownFolderName(preset.folder) + " " +
                    juce::String(std::get<double>(preset.sound.controls.at("tune"))));
        all.sort(false);
        return all.joinIntoString(", ");
    }
    // Under Saved, in their order. Such as "Snare 2, Boom 1".
    juce::String keptInSong() const
    {
        juce::StringArray all;
        for (const auto& saved : app.editor.song().savedSounds)
            all.add(toText(saved.name) + " " + juce::String(std::get<double>(saved.controls.at("tune"))));
        return all.joinIntoString(", ");
    }
    juce::String folders() const
    {
        juce::StringArray names;
        for (const auto& folder : presets.folders())
            names.add(folder.shownName());
        return names.joinIntoString(", ");
    }

    juce::Button& inList(const juce::String& name) { return test::buttonNamed(*page, name); }
    bool hasButton(const juce::String& name) { return hasButton(*page, name); }
    static bool hasButton(const juce::Component& parent, const juce::String& name)
    {
        return std::ranges::any_of(parent.getChildren(), [&](const juce::Component* child) {
            const auto isIt = dynamic_cast<const juce::Button*>(child) != nullptr && test::nameOf(*child) == name;
            return child->isVisible() && (isIt || hasButton(*child, name));
        });
    }
    void press(const juce::String& name)
    {
        test::press(*page, name);
        settle();
    }
    juce::String heading() { return test::find<juce::Label>(*inList("New folder").getParentComponent(), "").getText(); }

    // The line above the list, while somebody types a name there.
    juce::Component* line()
    {
        for (auto* child : page->titleRow().getChildren())
            if (dynamic_cast<NameEntry*>(child) != nullptr && child->isVisible())
                return child;
        return nullptr;
    }
    juce::Component& openLine()
    {
        auto* found = line();
        REQUIRE(found != nullptr);
        return *found;
    }
    juce::TextEditor& nameField()
    {
        const auto& parts = openLine().getChildren();
        const auto isField = [](auto* part) { return dynamic_cast<juce::TextEditor*>(part) != nullptr; };
        const auto found = std::ranges::find_if(parts, isField);
        REQUIRE(found != parts.end());
        return dynamic_cast<juce::TextEditor&>(**found);
    }
    juce::String message() { return test::find<juce::Label>(openLine(), "").getText(); }
    juce::Button& onLine(const juce::String& name) { return test::buttonNamed(openLine(), name); }
    void type(const juce::String& text)
    {
        nameField().setText(text);
        settle();
    }
    void agree(const juce::String& name)
    {
        REQUIRE(onLine(name).isEnabled());
        onLine(name).onClick();
        settle();
    }

    // As after the app was closed and started again.
    void openAgain()
    {
        const auto rules = soundRulesOf(test::smallTable());
        const auto file = songToText(app.editor.song(), rules).value();
        const auto opened = instrument.number().value();
        REQUIRE(app.workspace.openSong(songFromText(file, rules).value().song));
        instrument.open(opened);
        settle();
    }
    void addAndOpen(const Instrument& sound)
    {
        REQUIRE(app.workspace.change(addInstrument(sound)));
        instrument.open(instrument.instrumentCount());
        settle();
    }
    // The line for the name asks when nobody has said yet where the instrument belongs, such as in an opened song.
    void changeAndSave(double tune, bool asks = false)
    {
        REQUIRE(app.workspace.change(setInstrumentControl(instrument.number(), "tune", tune)));
        settle();
        const auto before = kept() + keptInSong();
        test::press(page->titleRow(), "Save sound");
        settle();
        REQUIRE((line() != nullptr) == asks);
        if (!asks)
            return;
        CHECK(kept() + keptInSong() == before);
        test::letTimeGoBy(600);
        agree("Replace");
    }

    // With the mouse
    void pressAt(const juce::Component& on) { window->pressAt(on, middleOf(on), time += 5000); }
    void moveTo(const juce::Component& over) { window->dragTo(over, middleOf(over), time += 20); }
    void release(const juce::Component& over)
    {
        window->releaseAt(over, middleOf(over), time += 20);
        settle();
    }
    void drag(const juce::String& sound, const juce::String& folder)
    {
        auto& from = inList(sound);
        pressAt(from);
        window->dragTo(from, middleOf(from).translated(-12, 12), time += 20);
        moveTo(inList(folder));
        release(inList(folder));
    }

    std::optional<test::HiddenWindow> window;
    juce::int64 time = 1000;

private:
    // Without it, the tests would ask for the real mouse, and on Windows also whether they are in front.
    const juce::ScopedValueSetter<bool (*)()> notLost{MouseCarry::isMouseLost, +[] { return false; }};
};
} // namespace

TEST_CASE("the mouse drags an own sound onto another folder")
{
    FoldersOnPage rig;
    rig.drag("Snare", "Pads");
    CHECK(rig.kept() == "Kick in Bass 3, Kick in Drums 1, Snare in Pads 2");
    CHECK(rig.heading() == "Moved to Pads");
    CHECK_FALSE(rig.hasButton("Snare")); // The list stays where it is.
    CHECK(rig.inList("Drums").getToggleState());
    CHECK(rig.sound().name == "Kick");
    test::letTimeGoBy(6500);
    CHECK(rig.heading() == "Sound for instrument 1");
}

TEST_CASE("a sound that is in use can move, and is still the one in use")
{
    FoldersOnPage rig;
    rig.drag("Kick", "Pads");
    CHECK(rig.kept() == "Kick in Bass 3, Kick in Pads 1, Snare in Drums 2");
    CHECK(rig.instrument.preset()->folder.name == "Pads");
    CHECK_FALSE(rig.instrument.differsFromPreset());
    CHECK(test::undoStepsIn(rig.app.editor) == 1); // Only what the rig itself has done.
}

TEST_CASE("nothing goes into Defaults, into its own folder or beside the folders")
{
    FoldersOnPage rig;
    const auto before = rig.kept();
    const auto song = rig.app.editor.song();
    for (const auto* name : {"Defaults", "Drums", "New folder", "Kick", "Snare"}) {
        CAPTURE(name);
        rig.drag("Snare", name);
        CHECK(rig.kept() == before);
        CHECK(rig.app.editor.song() == song);
        CHECK(rig.line() == nullptr);
        CHECK(rig.sound().name == "Kick"); // The press does not choose a sound either.
    }
}

TEST_CASE("the mouse drags no sound of Defaults")
{
    FoldersOnPage rig;
    const auto before = rig.kept();
    const auto song = rig.app.editor.song();
    rig.press("Defaults");
    for (const auto* folder : {"Pads", "This song"})
        rig.drag("Low", folder);
    CHECK(rig.presets.soundsIn({}).size() == test::smallPresets().size());
    CHECK(rig.kept() == before);
    CHECK(rig.app.editor.song() == song);
    CHECK(rig.line() == nullptr);
}

TEST_CASE("an own sound that is dragged onto This song is copied into it, in one Undo step")
{
    FoldersOnPage rig;
    const auto before = rig.kept();
    const auto song = rig.app.editor.song();
    const auto steps = test::undoStepsIn(rig.app.editor);
    rig.drag("Snare", "This song");
    CHECK(rig.keptInSong() == "Snare 2");
    CHECK(rig.heading() == "Copied to This song");
    CHECK(rig.inList("Drums").getToggleState()); // The list stays where it is.
    CHECK(rig.kept() == before);
    CHECK(rig.app.editor.song().instruments == song.instruments);
    CHECK(test::undoStepsIn(rig.app.editor) == steps + 1);

    REQUIRE(rig.own.remove({"Snare", "Drums"}));
    CHECK(rig.keptInSong() == "Snare 2");
    rig.app.workspace.undo();
    CHECK(rig.app.editor.song() == song);
}

TEST_CASE("a copy gets a number where its name is taken, and replaces nothing")
{
    FoldersOnPage rig;
    REQUIRE(rig.instrument.saveAs("KICK", {SoundFolder::Kind::song}, std::nullopt));
    rig.settle();
    rig.press("Drums");
    rig.drag("Kick", "This song");
    CHECK(rig.keptInSong() == "KICK 1, Kick 2 1");
    CHECK(rig.heading() == "Copied as Kick 2");
    rig.press("This song");
    rig.drag("KICK", "Bass");
    CHECK(rig.kept() == "KICK 2 in Bass 1, Kick in Bass 3, Kick in Drums 1, Snare in Drums 2");
    CHECK(rig.heading() == "Copied as KICK 2");
    CHECK(rig.line() == nullptr); // Nobody is asked.
}

TEST_CASE("the folders stay where they are under a sound, and scroll when it is held below them")
{
    FoldersOnPage rig;
    for (int number = 1; number <= 8; ++number)
        REQUIRE(rig.own.makeFolder("Rack " + std::to_string(number)));
    rig.press("Drums"); // This song and Defaults, Custom 1 and Bass, and in the last row in view Drums and Pads.
    const auto before = rig.kept();
    const auto topOf = [&](const juce::String& name) {
        return rig.page->getLocalPoint(&rig.inList(name), juce::Point<int>{}).y;
    };
    const auto top = topOf("Pads");
    auto& snare = rig.inList("Snare");
    rig.pressAt(snare);
    rig.window->dragTo(snare, middleOf(snare).translated(-12, 12), rig.time += 20);
    SUBCASE("on another folder")
    {
        rig.moveTo(rig.inList("Pads"));
        test::letTimeGoBy(1000);
        CHECK(topOf("Pads") == top);
        rig.release(rig.inList("Pads"));
        CHECK(rig.kept() == "Kick in Bass 3, Kick in Drums 1, Snare in Pads 2");
    }
    SUBCASE("on its own folder")
    {
        rig.moveTo(rig.inList("Drums"));
        test::letTimeGoBy(1000);
        CHECK(topOf("Pads") == top);
        rig.release(rig.inList("Drums"));
        CHECK(rig.kept() == before);
    }
    SUBCASE("below them, and then on the last one")
    {
        const auto& pads = rig.inList("Pads");
        rig.window->dragTo(pads, middleOf(pads).withY(static_cast<float>(pads.getHeight() + 8)), rig.time += 20);
        test::letTimeGoBy(3000);
        const auto& last = rig.inList("Rack 8");
        const auto* view = last.findParentComponentOfClass<juce::Viewport>();
        CHECK(view->getLocalBounds().contains(view->getLocalArea(&last, last.getLocalBounds())));
        rig.moveTo(rig.inList("Rack 8"));
        test::letTimeGoBy(1000);
        rig.release(rig.inList("Rack 8"));
        CHECK(rig.kept() == "Kick in Bass 3, Kick in Drums 1, Snare in Rack 8 2");
    }
}

TEST_CASE("the folders stay where they are under a line of In use as well")
{
    FoldersOnPage rig;
    for (int number = 1; number <= 8; ++number)
        REQUIRE(rig.own.makeFolder("Rack " + std::to_string(number)));
    rig.press("This song"); // Pads is in the last row in view.
    const auto topOfPads = [&] { return rig.page->getLocalPoint(&rig.inList("Pads"), juce::Point<int>{}).y; };
    const auto top = topOfPads();
    auto& line = rig.inList("Instrument 1: Kick");
    rig.pressAt(line);
    rig.window->dragTo(line, middleOf(line).translated(-12, 12), rig.time += 20);
    rig.moveTo(rig.inList("Pads"));
    test::letTimeGoBy(1000);
    CHECK(topOfPads() == top);
    rig.release(rig.inList("Pads"));
    CHECK(rig.kept() == "Kick 2 in Pads 1, Kick in Bass 3, Kick in Drums 1, Snare in Drums 2");
}

TEST_CASE("a sound under Saved that is dragged onto an own folder is copied there, and the song stays as it is")
{
    FoldersOnPage rig;
    REQUIRE(rig.instrument.saveAs("Boom", {SoundFolder::Kind::song}, std::nullopt));
    rig.settle();
    rig.press("This song");
    const auto song = rig.app.editor.song();
    const auto steps = test::undoStepsIn(rig.app.editor);
    rig.drag("Boom", "Pads");
    CHECK(rig.kept() == "Boom in Pads 1, Kick in Bass 3, Kick in Drums 1, Snare in Drums 2");
    CHECK(rig.heading() == "Copied to Pads");
    CHECK(rig.app.editor.song() == song);
    CHECK(test::undoStepsIn(rig.app.editor) == steps);
    CHECK(rig.instrument.preset()->folder.kind == SoundFolder::Kind::song);

    for (const auto* beside : {"This song", "Defaults", "New folder"})
        rig.drag("Boom", beside);
    CHECK(rig.own.all().size() == 4);
    CHECK(rig.app.editor.song() == song);
}

TEST_CASE("a line under In use can be dragged onto an own folder, with the sound as the instrument has it now")
{
    FoldersOnPage rig;
    REQUIRE(rig.app.workspace.change(addInstrument(test::smallPresets()[1].sound))); // "Low"
    REQUIRE(rig.app.workspace.change(setInstrumentControl(InstrumentNumber{1}, "tune", 5.0)));
    REQUIRE(rig.app.workspace.change(setInstrumentColour(InstrumentNumber{1}, OwnColour{0x37, 0xc9, 0x71})));
    rig.press("This song");
    const auto song = rig.app.editor.song();
    rig.drag("Instrument 1: Kick", "Pads");
    CHECK(rig.kept() == "Kick 2 in Pads 5, Kick in Bass 3, Kick in Drums 1, Snare in Drums 2");
    CHECK_FALSE(rig.presets.numbered(rig.number({"Kick 2", "Pads"}))->sound->colour);
    rig.drag("Instrument 1: Kick", "Drums"); // Beside the one that it came from.
    CHECK(rig.kept() == "Kick 2 in Drums 5, Kick 2 in Pads 5, Kick in Bass 3, Kick in Drums 1, Snare in Drums 2");
    CHECK(rig.instrument.preset()->folder.name == "Drums"); // The instrument does not go along.

    rig.drag("Instrument 2: Low", "Pads");
    CHECK(rig.presets.ownNumber({"Low 1", "Pads"}) != 0); // From Defaults, so it gets a number.
    CHECK(rig.heading() == "Copied as Low 1");
    for (const auto* beside : {"This song", "Instrument 2: Low"})
        rig.drag("Instrument 2: Low", beside);
    CHECK(rig.app.editor.song() == song); // The press does not choose a sound either.
    CHECK(rig.instrument.number() == InstrumentNumber{1});
}

TEST_CASE("an instrument still belongs to its own sound after that was copied into the song")
{
    FoldersOnPage rig;
    auto isSame = true;
    SUBCASE("with the same settings") {}
    SUBCASE("with other settings, so only its name says where it comes from")
    {
        isSame = false;
    }
    rig.addAndOpen(tuned("Snare", isSame ? 2 : 7));
    rig.press("Drums");
    rig.drag("Snare", "This song");
    CHECK(rig.keptInSong() == "Snare 2 2");
    CHECK(rig.heading() == "Copied as Snare 2");
    for (const auto isOpenedAgain : {false, true}) {
        CAPTURE(isOpenedAgain);
        if (isOpenedAgain)
            rig.openAgain();
        REQUIRE(rig.instrument.preset());
        CHECK(rig.instrument.preset()->folder.name == "Drums");
        CHECK(rig.instrument.preset()->sound->name == "Snare");
    }
    if (!isSame)
        return;
    rig.changeAndSave(5, true);
    CHECK(rig.kept() == "Kick in Bass 3, Kick in Drums 1, Snare in Drums 5");
    CHECK(rig.keptInSong() == "Snare 2 2");
}

TEST_CASE("an instrument that is in no folder does not belong to a copy of its sound")
{
    FoldersOnPage rig;
    REQUIRE(rig.app.workspace.change(addInstrument(tuned("Zap 2", 4))));
    rig.addAndOpen(tuned("Zap", 2));
    rig.press("This song");
    rig.drag("Instrument 3: Zap", "Pads");
    CHECK(rig.heading() == "Copied as Zap 3"); // The name of the other instrument is not free either.
    rig.drag("Instrument 3: Zap", "Pads");
    const juce::String kept = "Kick in Bass 3, Kick in Drums 1, Snare in Drums 2, Zap 3 in Pads 2, Zap 4 in Pads 2";
    CHECK(rig.kept() == kept);
    SUBCASE("now") {}
    SUBCASE("after the song is opened again")
    {
        rig.openAgain();
    }
    CHECK(rig.instrument.number() == InstrumentNumber{3});
    CHECK_FALSE(rig.instrument.preset());
    rig.changeAndSave(5);
    CHECK(rig.kept() == kept);
    CHECK(rig.keptInSong() == "Zap 5");
}

TEST_CASE("an instrument still belongs to the sound in the song after that was copied into a folder")
{
    FoldersOnPage rig;
    rig.addAndOpen(tuned("Zap", 2));
    REQUIRE(rig.instrument.saveAs("Zap", {SoundFolder::Kind::song}, std::nullopt));
    rig.settle();
    rig.press("This song");
    SUBCASE("as it is there, so the copy can have the same name")
    {
        rig.drag("Zap", "Pads");
        const juce::String kept = "Kick in Bass 3, Kick in Drums 1, Snare in Drums 2, Zap in Pads 2";
        CHECK(rig.kept() == kept);
        rig.openAgain();
        rig.changeAndSave(5, true);
        CHECK(rig.kept() == kept);
        CHECK(rig.keptInSong() == "Zap 5");
    }
    SUBCASE("as the instrument has it now")
    {
        REQUIRE(rig.app.workspace.change(setInstrumentControl(InstrumentNumber{2}, "tune", 7.0)));
        rig.settle();
        rig.drag("Instrument 2: Zap", "Pads");
        CHECK(rig.kept() == "Kick in Bass 3, Kick in Drums 1, Snare in Drums 2, Zap 2 in Pads 7");
        rig.openAgain();
    }
    REQUIRE(rig.instrument.preset());
    CHECK(rig.instrument.preset()->folder.kind == SoundFolder::Kind::song);
}

TEST_CASE("when the song has no room for a copy, the page says why and nothing changes")
{
    FoldersOnPage rig;
    std::string name = "Snare";
    juce::String shortReason;
    SUBCASE("because 200 sounds are in it")
    {
        auto song = rig.app.editor.song();
        for (int count = 0; count < mostSavedSounds; ++count)
            song.savedSounds.push_back(tuned(("Sound " + std::to_string(count)).c_str(), 1));
        REQUIRE(rig.app.workspace.openSong(std::move(song)));
    }
    SUBCASE("because the song could not be saved any more")
    {
        name = "Newer";
        shortReason = "This song is too big to save.";
        REQUIRE(rig.own.save({{.name = name, .controls = {{"sparkle", std::string(mostUnknownBytes, 'x')}}}, "Drums"}));
        rig.own.changes.sendChangeMessage();
    }
    rig.settle();
    rig.press("Drums");
    const auto song = rig.app.editor.song();
    const auto steps = test::undoStepsIn(rig.app.editor);
    rig.drag(toText(name), "This song");
    CHECK(rig.app.editor.song() == song);
    CHECK(test::undoStepsIn(rig.app.editor) == steps);
    CHECK(rig.heading() == (shortReason.isEmpty() ? "Sound for instrument 1" : shortReason));
    CHECK(rig.inList("New folder").isVisible() == shortReason.isNotEmpty()); // A long reason needs its room.
}

TEST_CASE("where a folder has the name already, the page asks for another one and replaces nothing")
{
    FoldersOnPage rig;
    rig.drag("Kick", "Bass");
    CHECK(rig.kept() == "Kick in Bass 3, Kick in Drums 1, Snare in Drums 2");
    REQUIRE(rig.line() != nullptr);
    CHECK(rig.nameField().getTitle() == "Name of the sound");
    CHECK(rig.nameField().getText() == "Kick 2");
    CHECK(rig.message() == "Goes into Bass. There it needs another name.");
    SUBCASE("and takes the one that it suggests")
    {
        rig.agree("Move");
        CHECK(rig.kept() == "Kick 2 in Bass 1, Kick in Bass 3, Snare in Drums 2");
        CHECK(rig.sound().name == "Kick 2"); // It is the one in use.
        CHECK(rig.heading() == "Moved to Bass");
        CHECK(rig.line() == nullptr);

        REQUIRE(rig.app.workspace.change(setInstrumentControl(rig.instrument.number(), "tune", 5.0)));
        rig.settle();
        test::press(rig.page->titleRow(), "Save sound");
        rig.settle();
        CHECK(rig.line() == nullptr); // It is the same sound, so nobody is asked.
        CHECK(rig.kept() == "Kick 2 in Bass 5, Kick in Bass 3, Snare in Drums 2");
    }
    SUBCASE("and not one that is taken as well")
    {
        rig.type("kick");
        CHECK(rig.message() == "Bass already has a sound with this name.");
        CHECK_FALSE(rig.onLine("Move").isEnabled());
        rig.nameField().keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
        rig.settle();
        CHECK(rig.line() != nullptr);
        CHECK(rig.kept() == "Kick in Bass 3, Kick in Drums 1, Snare in Drums 2");
    }
    SUBCASE("and Cancel leaves it where it is")
    {
        rig.agree("Cancel");
        CHECK(rig.kept() == "Kick in Bass 3, Kick in Drums 1, Snare in Drums 2");
        CHECK(rig.line() == nullptr);
    }
}

TEST_CASE("a sound does not take the place of a wave, and does not become one")
{
    FoldersOnPage rig;
    REQUIRE(rig.instrument.deleteFolder("Pads")); // So that Waves is in view.
    const DrawnWave tent{"Tent", {-10'000, 10'000, -10'000}};
    REQUIRE(rig.own.save(asOwnWave(tent)));
    REQUIRE(rig.own.save({tuned("Sea", 4), "Waves"})); // So the list shows this folder.
    auto wave = asOwnWave(tent);
    wave.folder = "Drums"; // Only in Waves it is a wave.
    REQUIRE(rig.own.save(wave));
    REQUIRE(rig.own.rename({"Snare", "Drums"}, "tent 2"));
    rig.own.changes.sendChangeMessage();
    rig.settle();

    CHECK_FALSE(rig.instrument.movePreset(rig.number({"tent 2", "Drums"}), {"TENT", "Waves"}));
    CHECK_FALSE(rig.instrument.movePreset(rig.number({"Tent", "Drums"}), {"Hill", "Waves"}));
    REQUIRE(rig.own.rename({"Tent", "Drums"}, "Hill"));
    rig.own.changes.sendChangeMessage();
    rig.settle();
    rig.drag("Hill", "Waves");
    CHECK_FALSE(rig.inList("New folder").isVisible()); // The page says why, and needs the room.
    CHECK(rig.heading() == "Sound for instrument 1");
    test::letTimeGoBy(6500);
    CHECK(rig.inList("New folder").isVisible());
    CHECK(rig.presets.numbered(rig.number({"Hill", "Drums"})));
    CHECK(rig.instrument.waves().allNamed("Tent").size() == 1);
}

TEST_CASE("a folder that somebody has pressed can get another name")
{
    FoldersOnPage rig;
    REQUIRE(rig.inList("Rename").isVisible()); // For the sound in use, until then.
    rig.press("Drums");
    CHECK_FALSE(rig.hasButton("Rename"));
    rig.press("Rename folder");
    CHECK(rig.nameField().getTitle() == "Name of the folder");
    CHECK(rig.nameField().getText() == "Drums");
    SUBCASE("with everything in it")
    {
        rig.type("Beats");
        rig.agree("Rename");
        CHECK(rig.folders() == "This song, Defaults, Custom 1, Bass, Beats, Pads");
        CHECK(rig.kept() == "Kick in Bass 3, Kick in Beats 1, Snare in Beats 2");
        CHECK(rig.inList("Beats").getToggleState());
        CHECK(rig.instrument.preset()->folder.name == "Beats");
    }
    SUBCASE("in other capitals")
    {
        rig.type("DRUMS");
        rig.agree("Rename");
        CHECK(rig.folders() == "This song, Defaults, Custom 1, Bass, DRUMS, Pads");
    }
    SUBCASE("but not that of another folder, or of the folder of the waves")
    {
        for (const auto* name : {"bass", "this song", "Defaults", "custom 1", "waves", ""}) {
            CAPTURE(name);
            rig.type(name);
            CHECK_FALSE(rig.onLine("Rename").isEnabled());
        }
        CHECK(rig.folders() == "This song, Defaults, Custom 1, Bass, Drums, Pads");
    }
    SUBCASE("and New folder still asks for a new one")
    {
        rig.press("New folder");
        CHECK(rig.nameField().getText() == "Custom 2");
        CHECK(rig.onLine("Create").isEnabled());
    }
}

TEST_CASE("Delete folder asks with the number of sounds, and deletes them too")
{
    FoldersOnPage rig;
    rig.press("Drums");
    rig.press("Delete folder");
    CHECK(rig.folders() == "This song, Defaults, Custom 1, Bass, Drums, Pads");
    const juce::String question = "Really delete 2 sounds and their folder Drums?";
    REQUIRE(rig.hasButton(question));
    SUBCASE("after a click that was meant")
    {
        test::letTimeGoBy(600);
        rig.press(question);
        CHECK(rig.folders() == "This song, Defaults, Custom 1, Bass, Pads");
        CHECK(rig.kept() == "Kick in Bass 3");
        CHECK(rig.sound().name == "Kick"); // The song keeps it, and only there it still is.
        CHECK(rig.inList("This song").getToggleState());
        CHECK(std::get<double>(rig.sound().controls.at("tune")) == 1);
    }
    SUBCASE("and a double click is none")
    {
        rig.press(question);
        CHECK(rig.kept() == "Kick in Bass 3, Kick in Drums 1, Snare in Drums 2");
    }
    SUBCASE("and not once another folder is open")
    {
        auto& remove = rig.inList(question);
        test::letTimeGoBy(600);
        rig.press("Bass");
        CHECK(test::nameOf(remove) == "Delete folder");
        CHECK(rig.kept() == "Kick in Bass 3, Kick in Drums 1, Snare in Drums 2");
    }
    SUBCASE("and not once it holds more than the question says")
    {
        REQUIRE(rig.own.save({tuned("Hat", 5), "Drums"}));
        rig.own.changes.sendChangeMessage();
        rig.settle();
        CHECK_FALSE(rig.hasButton(question));
        CHECK(rig.hasButton("Delete folder"));
    }
}

TEST_CASE("an empty folder goes without a question")
{
    FoldersOnPage rig;
    rig.press("Pads");
    rig.press("Delete folder");
    CHECK(rig.folders() == "This song, Defaults, Custom 1, Bass, Drums");
    CHECK(rig.kept() == "Kick in Bass 3, Kick in Drums 1, Snare in Drums 2");
}

TEST_CASE("after a press on a sound, Rename and Delete are for that sound again")
{
    FoldersOnPage rig;
    rig.press("Drums");
    REQUIRE(rig.hasButton("Delete folder"));
    SUBCASE("another one") { rig.press("Snare"); }
    SUBCASE("the one that is in use already") { rig.press("Kick"); }
    CHECK(rig.hasButton("Delete"));
    CHECK(rig.hasButton("Rename"));
    CHECK_FALSE(rig.hasButton("Delete folder"));
    for (const auto* folder : {"Defaults", "This song"}) { // Nobody can change these.
        rig.press(folder);
        CHECK(rig.hasButton("Delete"));
    }
}

TEST_CASE("a deleted Custom 1 comes back by its name, or when no other folder is left")
{
    FoldersOnPage rig;
    REQUIRE(rig.instrument.deleteFolder(""));
    CHECK(rig.folders() == "This song, Defaults, Bass, Drums, Pads");
    SUBCASE("by its name")
    {
        rig.press("New folder");
        rig.type("Custom 1");
        rig.agree("Create");
        CHECK(rig.folders() == "This song, Defaults, Custom 1, Bass, Drums, Pads");
        CHECK(rig.inList("Custom 1").getToggleState());
    }
    SUBCASE("as the last one")
    {
        REQUIRE(rig.own.save(asOwnWave({"Tent", {-10'000, 10'000, -10'000}}))); // The folder of the waves is none.
        for (const auto* folder : {"Bass", "Drums", "Pads"})
            REQUIRE(rig.instrument.deleteFolder(folder));
        CHECK(rig.folders() == "This song, Defaults, Custom 1");
    }
}
