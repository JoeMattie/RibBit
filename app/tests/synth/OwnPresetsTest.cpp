#include "SynthRig.h"
#include "songfile/format/FileLimits.h"

using namespace iconsequence;
using test::SynthRig;

namespace {
Instrument named(const std::string& name, double tune = 0)
{
    return {.name = name, .isDrum = false, .controls = {{"tune", tune}}};
}

const SoundFolder customOne{SoundFolder::Kind::own};
const SoundFolder drums{SoundFolder::Kind::own, "Drums"};

struct ListOfSounds : test::Rig {
    OwnPresetsInMemory own;
    const PresetList presets{test::smallPresets(), own, app};
};
} // namespace

TEST_CASE("own presets are listed by name, and names ignore the case of letters")
{
    OwnPresetsInMemory own;
    REQUIRE(own.save({named("Zap")}).ok());
    REQUIRE(own.save({named("Bass 10")}).ok());
    REQUIRE(own.save({named("bass 9")}).ok());
    REQUIRE(own.all().size() == 3);
    CHECK(own.all()[0].sound.name == "bass 9");
    CHECK(own.all()[1].sound.name == "Bass 10");

    CHECK_FALSE(own.save({named("ZAP", 7)}).ok());
    REQUIRE(own.replace(own.all()[2].number, {named("ZAP", 7)}).ok());
    CHECK(own.all().size() == 3);
    CHECK(own.all()[2].sound == named("ZAP", 7));

    REQUIRE(own.rename({"zap"}, "Air").ok());
    CHECK(own.all()[0].sound.name == "Air");
    REQUIRE(own.remove({"air"}).ok());
    CHECK(own.all().size() == 2);
    CHECK_FALSE(own.remove({"air"}).ok());
    CHECK_FALSE(own.rename({"air"}, "Water").ok());
}

TEST_CASE("the list has the built-in presets first, then the person's own")
{
    ListOfSounds rig;
    auto& own = rig.own;
    const auto& presets = rig.presets;
    REQUIRE(own.save({named("A first name")}).ok());
    const auto all = presets.all();
    REQUIRE(all.size() == 4);
    CHECK(all[0].sound->name == "Plain");
    CHECK_FALSE(all[2].isOwn());
    CHECK(all[3].isOwn());
}

TEST_CASE("names that cannot be used are refused with a reason")
{
    ListOfSounds rig;
    auto& own = rig.own;
    REQUIRE(own.save({named("Mine")}).ok());

    CHECK(PresetList::problemWithName(""));
    CHECK(PresetList::problemWithName("   "));
    CHECK(PresetList::problemWithName(juce::String::repeatedString("x", PresetList::longestName + 1)));
    CHECK_FALSE(PresetList::problemWithName(juce::String::repeatedString("x", PresetList::longestName)));
    CHECK_FALSE(PresetList::problemWithName("Mine")); // Saving again replaces it.
    CHECK_FALSE(PresetList::problemWithName("Plain")); // The built-in one stays as well.
}

TEST_CASE("a suggested name is always free and short enough")
{
    ListOfSounds rig;
    auto& own = rig.own;
    const auto& presets = rig.presets;
    const auto builtIn = presets.allNamed("Plain").front();
    CHECK(presets.suggestName(builtIn, customOne) == "Plain 1");
    REQUIRE(own.save({named("Plain 1")}).ok());
    CHECK(presets.suggestName(builtIn, customOne) == "Plain 2");
    CHECK(presets.suggestName(builtIn, drums) == "Plain 1");
    const auto mine = presets.allNamed("Plain 1").front();
    CHECK(presets.suggestName(mine, customOne) == "Plain 2"); // Not its own name, or Save as would replace it.
    CHECK(presets.suggestName(mine, drums) == "Plain 1");
    REQUIRE(own.save({named("PLAIN 1"), "Drums"}).ok());
    CHECK(presets.suggestName(presets.allNamed("Plain 1").front(), drums) == "Plain 2");
}

TEST_CASE("a suggested name counts on from any number at the end")
{
    ListOfSounds rig;
    auto& own = rig.own;
    const auto& presets = rig.presets;
    const auto suggestedBeside = [&](const std::string& name) {
        REQUIRE(own.save({named(name)}).ok());
        const auto another = named(name);
        return presets.suggestName({.sound = &another, .purpose = {}, .folder = customOne}, customOne);
    };
    CHECK(suggestedBeside("Kick 9") == "Kick 10");
    CHECK(suggestedBeside("Kick 999999999") == "Kick 1000000000");
    CHECK(suggestedBeside("808") == "809");
    // Too long to count on from, so it is part of the name.
    CHECK(suggestedBeside("Kick 2147483647") == "Kick 2147483647 2");
    CHECK(suggestedBeside("Kick 20261224093000") == "Kick 20261224093000 2");
    CHECK(suggestedBeside(std::string(PresetList::longestName, '9')).length() == PresetList::longestName);
    CHECK(suggestedBeside(std::string(PresetList::longestName, 'x')).length() == PresetList::longestName);
}

TEST_CASE("the other oscillators belong to a sound too, also when they are off")
{
    SynthRig rig;
    const auto isOther = [&](const ControlValues& oscillator) {
        const auto put = [&](Song& song) -> Status {
            song.instruments[0].otherOscillators[1] = oscillator;
            return Done{};
        };
        REQUIRE(rig.app.editor.apply({"Oscillator", std::nullopt, put}).ok());
        return rig.instrument.differsFromPreset();
    };
    const ControlValues second{{"tune", 5.0}};
    CHECK_FALSE(isOther({}));
    CHECK(isOther(second));
    CHECK(isOther({{"tune", 5.0}, {"oscillator", "off"}}));

    REQUIRE(isOther(second));
    REQUIRE(rig.instrument.saveAs("Two").ok());
    CHECK(rig.own.all().at(0).sound.otherOscillators[1] == second);
    CHECK_FALSE(rig.instrument.differsFromPreset());
    CHECK_FALSE(isOther({{"tune", 5.0}, {"oscillator", "on"}}));
    CHECK(isOther({{"tune", 6.0}}));
    CHECK(isOther({{"tune", 5.0}, {"oscillator", "off"}}));
    CHECK(isOther({}));
}

TEST_CASE("a copy of a sound has its other oscillators, a preset without them has none, and Undo brings them back")
{
    SynthRig rig;
    Instrument several = named("Several", 1);
    several.otherOscillators = {{{{"oscillator", "on"}, {"tune", 5.0}}, {}, {{"oscillator", "off"}, {"tune", 7.0}}}};
    REQUIRE(rig.app.editor.apply(replaceInstrument(InstrumentNumber{1}, several)).ok());

    rig.instrument.addCopy();
    REQUIRE(rig.app.editor.song().instruments.size() == 2);
    CHECK(rig.app.editor.song().instruments[1].otherOscillators == several.otherOscillators);

    rig.instrument.load(test::smallPresets()[0].sound);
    CHECK_FALSE(hasOtherOscillators(rig.app.editor.song().instruments[1]));
    REQUIRE(rig.app.editor.undo());
    CHECK(rig.app.editor.song().instruments[1].otherOscillators == several.otherOscillators);
    REQUIRE(rig.app.editor.redo());
    CHECK_FALSE(hasOtherOscillators(rig.app.editor.song().instruments[1]));
}

TEST_CASE("loading a preset copies it, and saving as leaves the original alone")
{
    SynthRig rig;
    auto& sound = rig.instrument;
    const auto original = test::smallPresets()[1].sound;
    sound.load(original);
    CHECK(rig.sound() == original);
    CHECK_FALSE(sound.differsFromPreset());

    sound.set(test::smallTableControl("tune"), 5);
    CHECK(sound.differsFromPreset());
    CHECK(test::smallPresets()[1].sound == original);

    REQUIRE(sound.saveAs("  My low one ").ok());
    CHECK(rig.sound().name == "My low one");
    CHECK_FALSE(sound.differsFromPreset());
    REQUIRE(rig.own.all().size() == 1);
    CHECK(rig.own.all()[0].sound == rig.sound());
    CHECK(test::smallPresets()[1].sound == original);

    // What is changed afterwards stays in the song until it is saved again.
    sound.set(test::smallTableControl("tune"), 9);
    CHECK(std::get<double>(rig.own.all()[0].sound.controls.at("tune")) == 5);

    CHECK_FALSE(sound.saveAs("  ").ok());
    CHECK(rig.sound().name == "My low one");
}

TEST_CASE("a sound takes the place of another one only when that is the one that was seen")
{
    SynthRig rig;
    REQUIRE(rig.own.save({named("Mine", 3)}).ok());
    const auto seen = rig.presets.ownNumber({"mine"});
    REQUIRE(seen > 0);
    CHECK_FALSE(rig.instrument.saveAs("Mine").ok()); // As a new one.

    REQUIRE(rig.own.remove({"Mine"}).ok());
    CHECK_FALSE(rig.instrument.saveAs("Mine", customOne, seen).ok());
    REQUIRE(rig.own.save({named("Mine", 5)}).ok());
    CHECK_FALSE(rig.instrument.saveAs("Mine", customOne, seen).ok()); // The same name, and another sound.
    CHECK(rig.own.all()[0].sound == named("Mine", 5));

    REQUIRE(rig.instrument.saveAs("Mine", customOne, rig.presets.ownNumber({"Mine"})).ok());
    REQUIRE(rig.own.all().size() == 1);
    CHECK(rig.own.all()[0].sound == rig.sound());
}

TEST_CASE("a song keeps its sound when the person's own preset is deleted or renamed elsewhere")
{
    SynthRig rig;
    rig.instrument.set(test::smallTableControl("tune"), 5);
    REQUIRE(rig.instrument.saveAs("Mine").ok());
    const auto sound = rig.sound();
    REQUIRE(rig.own.remove({"Mine"}).ok());
    CHECK(rig.sound() == sound);
    CHECK_FALSE(rig.instrument.preset());
    CHECK(rig.instrument.presetValue(test::smallTableControl("tune")) == 0); // The table's default.
}

TEST_CASE("renaming works on own presets only and never swallows another one")
{
    SynthRig rig;
    CHECK_FALSE(rig.instrument.renamePreset("New").ok()); // Plain is built in.
    REQUIRE(rig.instrument.saveAs("One").ok());
    REQUIRE(rig.instrument.saveAs("Two").ok());
    CHECK_FALSE(rig.instrument.renamePreset("one").ok());
    REQUIRE(rig.instrument.renamePreset("TWO").ok()); // Only the case of the letters.
    REQUIRE(rig.instrument.renamePreset("Three").ok());
    CHECK(rig.sound().name == "Three");
    CHECK(rig.own.all().size() == 2);
}

TEST_CASE("stepping through the presets visits all of them and comes round again")
{
    SynthRig rig;
    REQUIRE(rig.own.save({named("Mine")}).ok());
    for (const auto* name : {"Low", "Thud", "Mine", "Plain"}) {
        rig.instrument.loadNext(1);
        CHECK(rig.sound().name == name);
    }
    rig.instrument.loadNext(-1);
    CHECK(rig.sound().name == "Mine");

    // An instrument whose name is no preset starts at the beginning, or at the end.
    REQUIRE(rig.app.editor.apply(renameInstrument(rig.instrument.number(), "Unknown")).ok());
    rig.instrument.loadNext(1);
    CHECK(rig.sound().name == "Plain");
    REQUIRE(rig.app.editor.apply(renameInstrument(rig.instrument.number(), "Unknown")).ok());
    rig.instrument.loadNext(-1);
    CHECK(rig.sound().name == "Mine");
}

TEST_CASE("a sound from a newer app is loaded with everything in it, unless the song could not be saved then")
{
    SynthRig rig;
    const auto before = rig.app.editor.song();
    Instrument newer{.name = "Newer", .isDrum = false, .controls = {{"sparkle", std::string(1'000, 'x')}}};
    SUBCASE("it fits")
    {
        rig.instrument.load(newer);
        CHECK(rig.sound() == newer);
    }
    SUBCASE("it does not")
    {
        newer.controls["sparkle"] = std::string(mostUnknownBytes, 'x');
        rig.instrument.load(newer);
        CHECK(rig.app.editor.song() == before);
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}
