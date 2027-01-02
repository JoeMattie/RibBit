// The person's own drawn waves in the list, for every sound of every song.

#include "../PressClock.h"
#include "DrawingRig.h"

using namespace iconsequence;
using test::DrawingRig;

namespace {
// It has to be there before the page is.
struct WithClock {
    test::PressClock presses;
};

struct OwnWavesRig : WithClock, DrawingRig {
    // Draws a wave and saves it. The sound plays it then.
    void keep(const juce::String& newName, bool isHill = true)
    {
        drawNew();
        draw(isHill);
        name().setText(newName);
        settle();
        save().onClick();
        settle();
        REQUIRE_FALSE(isDrawing());
    }
    // Makes sure that somebody has saved these in another song.
    void keepElsewhere(const DrawnWave& wave)
    {
        REQUIRE(own.save(asOwnWave(wave)).ok());
        own.changes.sendChangeMessage();
        settle();
    }
    void openNewSound()
    {
        REQUIRE(app.workspace.change(addInstrument({.name = "Other"})));
        instrument.open(static_cast<int>(app.editor.song().instruments.size()));
        settle();
    }
    // Those after the built-in ones, in the order of the list.
    juce::String drawnInList()
    {
        const auto& wave = controlInfo(Control::waveform);
        juce::StringArray names;
        for (int place = static_cast<int>(Waveform::drawn); place < instrument.choicesNow(wave); ++place)
            names.add(instrument.nameOfChoice(wave, place));
        return names.joinIntoString(", ");
    }
    juce::Button& button(const juce::String& waveName) { return test::buttonNamed(*page, "Wave " + waveName); }
    void choose(const juce::String& waveName)
    {
        button(waveName).onClick();
        settle();
    }
    juce::Button* deleteButton()
    {
        for (auto* child : choices("waveform")->getChildren())
            if (auto* found = dynamic_cast<DeleteWaveButton*>(child); found != nullptr && found->isVisible())
                return found;
        return nullptr;
    }
};

const DrawnWave tent{"Tent", {-10'000, 10'000, -10'000}};
const DrawnWave steps{"Steps", {-10'000, -10'000, 10'000, 10'000}};
const DrawnWave foreign{"From a friend", {0, 10'000, 0, -10'000, 0}};
const SoundFolder inWaves{SoundFolder::Kind::own, "Waves"};
} // namespace

TEST_CASE("a saved wave is in the list of every other sound, and each sound gets a copy")
{
    OwnWavesRig rig;
    rig.keep("Zigzag");
    CHECK(rig.drawnInList() == "Zigzag"); // Once, although this sound has a copy too.
    CHECK(rig.button("Zigzag").getToggleState());
    rig.keepElsewhere(steps);
    CHECK(rig.drawnInList() == "Steps, Zigzag");
    CHECK(rig.button("Zigzag").getToggleState());

    rig.openNewSound();
    CHECK(rig.drawnInList() == "Steps, Zigzag");
    CHECK(rig.drawnWave() == nullptr);
    const auto stepsBefore = test::undoStepsIn(rig.app.editor);
    rig.choose("Steps");
    CHECK(test::undoStepsIn(rig.app.editor) == stepsBefore + 1);
    REQUIRE(rig.drawnWave() != nullptr);
    CHECK(*rig.drawnWave() == steps);
    CHECK(rig.button("Steps").getToggleState());
    CHECK_FALSE(rig.button("Zigzag").getToggleState());
}

TEST_CASE("choosing a built-in wave leaves the drawing in the sound")
{
    OwnWavesRig rig;
    rig.keepElsewhere(tent);
    rig.choose("Tent");
    rig.choose("Saw");
    CHECK(rig.sound().controls.at("waveform") == ControlValue("saw"));
    REQUIRE(rig.drawnWave() != nullptr);
    CHECK(*rig.drawnWave() == tent);
}

TEST_CASE("Write accepts the same drawing under a capitalized name")
{
    OwnWavesRig rig;
    rig.keepElsewhere(tent);
    rig.put("drawn_wave", DrawnWave{"tent", tent.points});
    rig.put("waveform", "drawn");
    REQUIRE(rig.drawnInList() == "Tent");
    rig.armNote();
    rig.choose("Saw");
    rig.choose("Tent");
    CHECK(rig.inArmedNote() == ControlChanges{{"instrument.1.waveform", "drawn"}});
}

TEST_CASE("a different wave of the same name is labelled as the sound's copy")
{
    OwnWavesRig rig;
    rig.keepElsewhere(tent);
    rig.put("drawn_wave", DrawnWave{"Tent", steps.points});
    rig.put("waveform", "drawn");
    CHECK(rig.drawnInList() == "Tent, Tent (in sound)");
}

TEST_CASE("saving under the name of an own wave asks first, and sounds with the old one keep it")
{
    OwnWavesRig rig;
    rig.keep("Mine", true);
    rig.openNewSound();
    rig.drawNew();
    rig.draw(false);
    rig.name().setText("mine");
    rig.settle();
    auto& replace = test::buttonNamed(rig.nameLine(), "Replace");
    REQUIRE(replace.isEnabled());
    rig.name().onReturnKey(); // Return is not enough to lose a wave.
    CHECK(rig.isDrawing());
    CHECK(rig.instrument.waves().allNamed("Mine").size() == 1);
    CHECK(drawnWaveIn(rig.instrument.waves().allNamed("Mine").at(0).sound->controls)->points.at(256) > 0);

    rig.presses.wait(2000);
    replace.onClick();
    rig.settle();
    CHECK_FALSE(rig.isDrawing());
    REQUIRE(rig.instrument.waves().allNamed("mine").size() == 1);
    CHECK(rig.middleOfDrawing() == -10'000);
    CHECK(rig.drawnInList() == "mine");

    rig.instrument.open(1);
    rig.settle();
    CHECK(rig.middleOfDrawing() == 10'000);
    CHECK(rig.drawnInList() == "mine, Mine (in sound)"); // The new one of the list, and last the old one of this sound.
}

TEST_CASE("an own wave can be deleted after a question, and the sounds that use it keep it")
{
    OwnWavesRig rig;
    CHECK(rig.deleteButton() == nullptr); // Saw is built in.
    rig.keepElsewhere(steps);
    rig.keepElsewhere(tent);
    rig.choose("Tent");
    REQUIRE(rig.deleteButton() != nullptr);
    rig.deleteButton()->onClick();
    CHECK(rig.deleteButton()->getButtonText() == "Really delete?");
    CHECK(rig.drawnInList() == "Steps, Tent");

    SUBCASE("choosing another wave takes the question back")
    {
        rig.choose("Steps");
        CHECK(rig.deleteButton()->getButtonText() == "Delete");
        rig.choose("Saw");
        CHECK(rig.deleteButton() == nullptr);
        CHECK(rig.drawnInList() == "Steps, Tent");
    }
    SUBCASE("the second click deletes")
    {
        rig.presses.wait(1000);
        rig.deleteButton()->onClick();
        rig.settle();
        CHECK(rig.instrument.waves().allNamed("Tent").empty());
        CHECK(*rig.drawnWave() == tent);
        CHECK(rig.deleteButton() == nullptr);
        CHECK(rig.drawnInList() == "Steps, Tent");

        rig.choose("Saw");
        CHECK(rig.drawnInList() == "Steps, Tent");
        rig.app.workspace.undo();
        CHECK(*rig.drawnWave() == tent);
        rig.openNewSound();
        CHECK(rig.drawnInList() == "Steps");
    }
}

TEST_CASE("a wave from somebody else's song is in the list of its own oscillator only")
{
    OwnWavesRig rig;
    rig.keepElsewhere(steps);
    rig.put("drawn_wave", foreign);
    rig.put("waveform", "drawn");
    CHECK(rig.drawnInList() == "Steps, From a friend");
    CHECK(rig.button("From a friend").getToggleState());
    CHECK(rig.deleteButton() == nullptr);
    CHECK(rig.own.all().size() == 1);
    rig.choose("Saw"); // It stays, because it is nowhere else.
    CHECK(rig.drawnInList() == "Steps, From a friend");
    rig.openNewSound();
    CHECK(rig.drawnInList() == "Steps");
}

TEST_CASE("each button in the list has a place of its own, also when Delete comes as a wave goes")
{
    OwnWavesRig rig;
    rig.keepElsewhere(steps);
    rig.put("drawn_wave", foreign);
    rig.put("waveform", "drawn");
    const auto check = [&] {
        std::vector<juce::Rectangle<int>> places;
        for (const auto* child : rig.choices("waveform")->getChildren())
            if (child->isVisible())
                places.push_back(child->getBounds());
        for (size_t one = 0; one < places.size(); ++one) {
            CHECK_FALSE(places[one].isEmpty());
            for (size_t other = 0; other < one; ++other)
                CHECK_FALSE(places[one].intersects(places[other]));
        }
        return places.size();
    };
    const auto before = check();
    rig.choose("Steps");
    CHECK(rig.drawnInList() == "Steps");
    REQUIRE(rig.deleteButton() != nullptr);
    CHECK(check() == before);
}

TEST_CASE("the keys reach a foreign drawing from the last built-in wave")
{
    OwnWavesRig rig;
    rig.keepElsewhere(tent);
    rig.put("drawn_wave", foreign);
    rig.put("waveform", "clap");
    auto& waves = *rig.choices("waveform");
    REQUIRE(waves.keyPressed(juce::KeyPress{juce::KeyPress::rightKey}));
    REQUIRE(*rig.drawnWave() == tent);
    REQUIRE(waves.keyPressed(juce::KeyPress{juce::KeyPress::rightKey}));
    CHECK(*rig.drawnWave() == foreign);
}

TEST_CASE("the keys go through the own waves too, in one undo step, and back to where they began")
{
    OwnWavesRig rig;
    rig.keepElsewhere(steps);
    rig.keepElsewhere(tent);
    rig.put("drawn_wave", foreign);
    rig.put("waveform", "drawn");
    const auto before = rig.sound();
    const auto stepsBefore = test::undoStepsIn(rig.app.editor);
    auto& waves = *rig.choices("waveform");
    const auto press = [&](int key) {
        CHECK(waves.keyPressed(juce::KeyPress{key}));
        const auto isDrawn = rig.sound().controls.at("waveform") == ControlValue{"drawn"};
        return isDrawn ? rig.drawnWave()->name : "built in";
    };
    CHECK(press(juce::KeyPress::rightKey) == "From a friend"); // The last one.
    CHECK(press(juce::KeyPress::leftKey) == "Tent");
    CHECK(press(juce::KeyPress::leftKey) == "Steps");
    CHECK(press(juce::KeyPress::leftKey) == "built in");
    CHECK(rig.sound().controls.at("drawn_wave") == ControlValue{foreign});
    CHECK(press(juce::KeyPress::rightKey) == "Steps");
    CHECK(press(juce::KeyPress::rightKey) == "Tent");
    CHECK(press(juce::KeyPress::rightKey) == "From a friend");
    CHECK(rig.sound() == before);
    CHECK(press(juce::KeyPress::leftKey) == "Tent");
    CHECK(test::undoStepsIn(rig.app.editor) == stepsBefore + 1);
}

TEST_CASE("an armed automation note takes every wave but another drawn one, and the sound keeps its own")
{
    OwnWavesRig rig;
    rig.keepElsewhere(steps);
    rig.keepElsewhere(tent);
    rig.choose("Tent");
    const auto before = rig.sound();
    rig.armNote();
    test::Ear ear{rig.app.workspace};
    const auto inNote = [](const char* wave) { return ControlChanges{{"instrument.1.waveform", wave}}; };

    SUBCASE("by click")
    {
        rig.choose("Steps");
        CHECK(ear.message.contains("Write"));
        CHECK(rig.inArmedNote().empty());
        CHECK(rig.button("Tent").getToggleState());
        rig.choose("Saw");
        CHECK(rig.inArmedNote() == inNote("saw"));
        CHECK(rig.drawnInList() == "Steps, Tent");
        rig.choose("Tent");
        CHECK(rig.inArmedNote() == inNote("drawn"));
    }
    SUBCASE("with the keys, which go on past the other one")
    {
        auto& waves = *rig.choices("waveform");
        waves.keyPressed(juce::KeyPress{juce::KeyPress::leftKey});
        CHECK(ear.message.contains("Write"));
        CHECK(rig.inArmedNote().empty());
        waves.keyPressed(juce::KeyPress{juce::KeyPress::leftKey});
        CHECK(rig.inArmedNote() == inNote("clap"));
    }
    SUBCASE("and Delete changes only the list")
    {
        rig.deleteButton()->onClick();
        rig.presses.wait(1000);
        rig.deleteButton()->onClick();
        rig.settle();
        CHECK(rig.instrument.waves().allNamed("Tent").empty());
        CHECK(rig.inArmedNote().empty());
        CHECK(rig.deleteButton() == nullptr);
        CHECK(rig.button("Tent").getToggleState());
    }
    CHECK(rig.sound() == before);
    CHECK(rig.app.workspace.isArmed());
}

TEST_CASE("own waves are not among the sounds, but a sound in a folder with the same name is")
{
    OwnWavesRig rig;
    rig.keepElsewhere(tent);
    REQUIRE(rig.own.save({.sound = {.name = "Sea", .controls = {{"waveform", "hiss"}}}, .folder = "Waves"}).ok());
    CHECK(rig.presets.allNamed("Tent").empty());
    CHECK(rig.presets.allNamed("Sea").size() == 1);
    CHECK(rig.instrument.waves().allNamed("Sea").empty());
    CHECK(rig.presets.ownNumber({"Tent", "Waves"}) == 0);

    const Instrument another{.name = "Tent"};
    const PresetList::Entry sound{.sound = &another, .purpose = {}, .folder = {SoundFolder::Kind::own}};
    CHECK(rig.presets.suggestName(sound, inWaves) == "Tent 2"); // Both would be the same file.
    CHECK(rig.presets.suggestName(sound, {SoundFolder::Kind::own}) == "Tent");
}

TEST_CASE("the list of sounds shows the folder of the waves only while a sound is in it too")
{
    OwnWavesRig rig;
    const auto folders = [&] {
        juce::StringArray names;
        for (const auto& folder : rig.presets.folders())
            names.add(folder.shownName());
        return names.joinIntoString(", ");
    };
    rig.keep("Zigzag");
    rig.keepElsewhere(tent);
    CHECK(folders() == "This song, Defaults, Custom 1");
    REQUIRE(rig.own.save({.sound = {.name = "Sea", .controls = {{"waveform", "hiss"}}}, .folder = "Waves"}).ok());
    CHECK(folders() == "This song, Defaults, Custom 1, Waves");
    CHECK(rig.presets.soundsIn(inWaves).size() == 1);
    REQUIRE(rig.own.remove({"Sea", "Waves"}).ok());
    CHECK(folders() == "This song, Defaults, Custom 1");
}

TEST_CASE("a sound and a wave never have the same name in the folder of the waves, and neither replaces the other")
{
    OwnWavesRig rig;
    rig.keepElsewhere(tent);
    const auto keepSound = [&](const char* name) {
        const Instrument sound{.name = name, .controls = {{"waveform", "hiss"}}};
        REQUIRE(rig.own.save({.sound = sound, .folder = "Waves"}).ok());
    };
    keepSound("Sea");
    SUBCASE("as the line for a sound says")
    {
        auto& typed = test::find<juce::TextEditor>(rig.page->titleRow(), "Name of the sound");
        test::press(rig.page->titleRow(), "Save as");
        rig.settle();
        test::press(*rig.page, "Waves");
        typed.setText("tent");
        rig.settle();
        auto& save = test::buttonNamed(*typed.getParentComponent(), "Save"); // And not Replace.
        CHECK_FALSE(save.isEnabled());
        typed.onReturnKey();
        CHECK(rig.own.all().size() == 2);
        test::press(*rig.page, "Custom 1");
        rig.settle();
        CHECK(save.isEnabled());
    }
    SUBCASE("as the line for a wave says")
    {
        rig.drawNew();
        rig.draw();
        rig.name().setText("SEA");
        rig.settle();
        CHECK_FALSE(rig.save().isEnabled());
        rig.name().onReturnKey();
        CHECK(rig.isDrawing());
        rig.name().setText("Seas");
        rig.settle();
        CHECK(rig.save().isEnabled());
    }
    SUBCASE("so the name to begin with is a free one")
    {
        keepSound("Mine 1");
        rig.drawNew();
        CHECK(rig.name().getText() == "Mine 2");
    }
    CHECK(*drawnWaveIn(rig.instrument.waves().allNamed("Tent").front().sound->controls) == tent);
}

TEST_CASE("neither do names that differ only in the case of a letter with an accent")
{
    OwnWavesRig rig;
    rig.keepElsewhere({"Été", tent.points});
    const auto soundCalled = [](const char* name) {
        return OwnPreset{.sound = {.name = name, .controls = {{"waveform", "hiss"}}}, .folder = "Waves"};
    };
    REQUIRE(rig.own.save(soundCalled("Ölig")).ok());
    for (const auto* name : {"été", "ÉTÉ", "e\u0301te\u0301"}) { // The last one writes its accents as letters.
        CAPTURE(name);
        CHECK(rig.presets.problemWith({name, "Waves"}));
        CHECK_FALSE(rig.instrument.saveAs(juce::String::fromUTF8(name), inWaves).ok());
        CHECK_FALSE(rig.own.save(soundCalled(name)).ok());
    }
    CHECK_FALSE(rig.presets.problemWith({"Ete", "Waves"})); // These are other letters.
    CHECK(rig.instrument.waves().problemWith(idOfOwnWave("ölig")));
    CHECK_FALSE(rig.instrument.saveWave({"ölig", steps.points}, 0).ok());
    CHECK(rig.own.all().size() == 2);
    REQUIRE(rig.instrument.waves().allNamed("Été").size() == 1);
    CHECK(drawnWaveIn(rig.instrument.waves().allNamed("Été").front().sound->controls)->points == tent.points);
}

TEST_CASE("Save as into the folder of the waves neither replaces a wave nor makes one")
{
    OwnWavesRig rig;
    rig.keepElsewhere(tent);
    SUBCASE("under the name of a wave")
    {
        CHECK_FALSE(rig.instrument.saveAs("tent", inWaves, rig.presets.soundNamed("tent", inWaves)).ok());
    }
    SUBCASE("with a sound that has nothing but a wave")
    {
        rig.openNewSound();
        rig.put("drawn_wave", foreign);
        rig.put("waveform", "drawn");
        CHECK_FALSE(rig.instrument.saveAs("Friend", inWaves).ok());
        REQUIRE(rig.instrument.saveAs("Friend", {SoundFolder::Kind::own}).ok()); // It is a sound everywhere else.
        CHECK(rig.presets.allNamed("Friend").size() == 1);
    }
    REQUIRE(rig.instrument.waves().allNamed("Tent").size() == 1);
    CHECK(*drawnWaveIn(rig.instrument.waves().allNamed("Tent").front().sound->controls) == tent);
    CHECK(rig.drawnInList().contains("Tent"));
    CHECK(rig.instrument.waves().allNamed("Friend").empty());
}

TEST_CASE("an own wave is still one when its file has named all the other settings at their usual values")
{
    auto preset = asOwnWave(tent);
    for (const auto& info : controlTable())
        preset.sound.controls.try_emplace(std::string{info.id}, toStore(info, info.defaultValue));
    REQUIRE(ownWaveIn(preset) != nullptr);
    CHECK(*ownWaveIn(preset) == tent);

    SUBCASE("but not with another value") { preset.sound.controls["sustain"] = 20.0; }
    SUBCASE("but not with a setting of a newer version") { preset.sound.controls["shimmer"] = 1.0; }
    SUBCASE("but not when it does not play the drawing") { preset.sound.controls["waveform"] = "saw"; }
    SUBCASE("but not with a second oscillator") { preset.sound.otherOscillators.at(0) = {{"oscillator", "on"}}; }
    SUBCASE("but not in another folder") { preset.folder = {}; }
    CHECK(ownWaveIn(preset) == nullptr);
}

TEST_CASE("a sound does not get the name of a wave in the same folder, so that Delete never takes the wave")
{
    OwnWavesRig rig;
    rig.keepElsewhere(tent);
    const Instrument sea{.name = "Zig", .controls = {{"waveform", "hiss"}}};
    REQUIRE(rig.own.save({.sound = sea, .folder = "Waves"}).ok());
    rig.instrument.load(sea, rig.presets.ownNumber({"Zig", "Waves"}));
    rig.settle();

    CHECK_FALSE(rig.instrument.renamePreset("tent"));
    CHECK(rig.sound().name == "Zig");
    CHECK(rig.instrument.waves().allNamed("Tent").size() == 1);
    REQUIRE(rig.instrument.renamePreset("ZIG"));
    REQUIRE(rig.instrument.deletePreset());
    CHECK(rig.instrument.waves().allNamed("Tent").size() == 1);
    CHECK(rig.presets.allNamed("Zig").empty());
}

TEST_CASE("a note can still play the drawn wave after the sound switches to Saw")
{
    OwnWavesRig rig;
    rig.keepElsewhere(tent);
    rig.choose("Tent");
    rig.armNote();
    rig.choose("Saw");
    rig.choose("Tent");
    REQUIRE(rig.inArmedNote().at("instrument.1.waveform") == ControlValue("drawn"));
    rig.app.workspace.showSide(PatternSide::notes);
    rig.settle();
    rig.choose("Saw");
    CHECK(rig.sound().controls.at("waveform") == ControlValue("saw"));
    REQUIRE(rig.drawnWave() != nullptr);
    CHECK(*rig.drawnWave() == tent);
}

TEST_CASE("a deleted wave remains available in the other sound after choosing Saw")
{
    OwnWavesRig rig;
    rig.keepElsewhere(tent);
    rig.choose("Tent");
    rig.openNewSound();
    rig.choose("Tent");
    rig.deleteButton()->onClick();
    rig.presses.wait(1000);
    rig.deleteButton()->onClick();
    rig.settle();
    rig.instrument.open(1);
    rig.settle();
    rig.choose("Saw");
    REQUIRE(rig.drawnWave() != nullptr);
    CHECK(*rig.drawnWave() == tent);
}

TEST_CASE("separate arrow presses can pass a refused wave while Write is on")
{
    OwnWavesRig rig;
    rig.keepElsewhere(steps);
    rig.keepElsewhere(tent);
    rig.choose("Tent");
    rig.armNote();
    auto& waves = *rig.choices("waveform");
    REQUIRE(waves.keyPressed(juce::KeyPress{juce::KeyPress::leftKey}));
    REQUIRE(rig.inArmedNote().empty());
    test::letTimeGoBy(400);
    REQUIRE(waves.keyPressed(juce::KeyPress{juce::KeyPress::leftKey}));
    CHECK(rig.inArmedNote() == ControlChanges{{"instrument.1.waveform", "clap"}});
}
