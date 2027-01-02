// Presets for the effects: those that come with the app, their name and arrows in the row, and the list of all.

#include "PresetPage.h"
#include "mixer/EqCurve.h"
#include "synth/mix/CrusherEffect.h"
#include "synth/mix/Headroom.h"

#include <cmath>
#include <numbers>
#include <set>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
juce::StringArray namesFor(const Effect& effect)
{
    juce::StringArray names;
    for (const auto& preset : mixer::defaultPresetsFor(effect))
        names.add(preset.name);
    return names;
}

const mixer::EffectPreset& defaultPreset(const Effect& effect, const juce::String& name)
{
    return mixer::defaultPresetsFor(effect).at(static_cast<size_t>(namesFor(effect).indexOf(name)));
}
} // namespace

TEST_CASE("each kind of effect has at least 15 distinct presets, and the first is how it comes into the rack")
{
    for (const auto& kind : mixer::effectKinds()) {
        CAPTURE(std::string{kind.name});
        const auto& presets = mixer::defaultPresetsFor(kind.usual);
        REQUIRE_FALSE(presets.empty());
        CHECK(presets.size() >= 15);
        CHECK(presets.front().settings == kind.usual);
        for (const auto& preset : presets) {
            CAPTURE(preset.name);
            CHECK_FALSE(preset.name.empty());
            CHECK_FALSE(preset.purpose.empty());
            REQUIRE(mixer::kindOf(preset.settings) == &kind);
            const auto twins = std::ranges::count_if(presets, [&](const mixer::EffectPreset& other) {
                return other.name == preset.name || other.purpose == preset.purpose || other.id == preset.id ||
                       mixer::haveSameSettings(other.settings, preset.settings);
            });
            CHECK(twins == 1); // Itself.
            const auto check = [&](const mixer::EffectSetting& setting) {
                CAPTURE(std::string{setting.name});
                auto byHand = preset.settings;
                setting.write(byHand, setting.read(preset.settings));
                CHECK(byHand == preset.settings);
            };
            if (kind.mix)
                check(*kind.mix);
            if (kind.outputVolume)
                check(*kind.outputVolume);
            for (const auto& list : kind.lists)
                check(list);
            for (const auto& row : kind.rows)
                for (const auto& setting : row.settings)
                    check(setting);
        }
    }
    CHECK(mixer::defaultPresetsFor(NoEffect{}).empty());
    std::set<Amp::Model> ampModels;
    for (const auto& preset : mixer::defaultPresetsFor(Amp{}))
        ampModels.insert(std::get<Amp>(preset.settings).model);
    CHECK(static_cast<int>(ampModels.size()) == Amp::modelCount);
}

TEST_CASE("each pedal can select its fifteenth preset and recall it from the settings alone")
{
    PresetPage rig;
    for (const auto& kind : mixer::effectKinds()) {
        CAPTURE(std::string{kind.name});
        rig.putOnMaster(3, kind.usual);
        rig.openList();
        const auto names = rig.namesInList();
        REQUIRE(names.size() >= 15);
        rig.choose(names[14]);
        const auto& chosen = mixer::defaultPresetsFor(kind.usual).at(14);
        CHECK(rig.app.editor.song().masterEffects[2] == chosen.settings);
        CHECK(rig.lit() == juce::String{chosen.name});
        rig.pressName();
        rig.undo();
        CHECK(rig.app.editor.song().masterEffects[2] == kind.usual);
        rig.putOnMaster(3, chosen.settings);
        CHECK(rig.preset() == juce::String{chosen.name});
    }
}

TEST_CASE("the arrows go through all presets in turn, each is one step for Undo, and On stays as it is")
{
    PresetPage rig;
    for (const bool isOn : {true, false}) {
        CAPTURE(isOn);
        if (!isOn)
            rig.press("FX 5 Dolphin Jumper (Pumper)");
        const auto before = rig.app.editor.song();
        const auto& presets = mixer::defaultPresetsFor(Pumper{});
        const auto check = [&](const mixer::EffectPreset& now) {
            CAPTURE(now.name);
            CHECK(rig.preset() == juce::String{now.name});
            CHECK(isSwitchedOn(rig.effect()) == isOn);
            CHECK(mixer::haveSameSettings(rig.effect(), now.settings));
            auto others = rig.app.editor.song();
            others.effects[4] = before.effects[4];
            CHECK(others == before);
        };
        check(presets.front());
        for (size_t step = 1; step <= presets.size(); ++step) {
            rig.press(arrowOn);
            check(presets[step % presets.size()]);
        }
        rig.press(arrowBack);
        check(presets.back());
        for (size_t step = presets.size(); step >= 1; --step) {
            rig.undo();
            check(presets[step % presets.size()]);
        }
        rig.undo();
        CHECK(rig.app.editor.song() == before);
        check(presets.front());
    }
}

TEST_CASE("the row names a preset by its settings, and says so when there is none like that")
{
    PresetPage rig;
    CHECK(rig.preset() == "On every beat");
    rig.putEffect(6, Pumper{.depth = PumperDepth{100}, .isOn = false});
    CHECK(rig.preset() == "Deep");
    rig.putEffect(7, Pumper{.depth = PumperDepth{42}});
    CHECK(rig.preset() == "No preset");

    SUBCASE("the arrow to the right starts with the first one")
    {
        rig.press(arrowOn);
        CHECK(rig.preset() == "On every beat");
    }
    SUBCASE("the arrow to the left starts with the last one")
    {
        rig.press(arrowBack);
        CHECK(rig.preset() == juce::String{mixer::defaultPresetsFor(Pumper{}).back().name});
    }
    SUBCASE("the list has none lit")
    {
        rig.openList();
        CHECK(rig.lit().isEmpty());
    }
}

TEST_CASE("the presets of the filter make up for the loudness that they take away")
{
    PresetPage rig;
    const std::vector<std::pair<juce::String, int>> gains{
        // In halves of a decibel.
        {"Darker", 5},       {"Under water", 7}, {"Only bass", 4}, {"Thinner", 3},
        {"Only treble", 15}, {"Telephone", 16},  {"Whistle", 14}, {"Sub cleanup", 0},
        {"Soft cymbals", 1}, {"Hollow keys", 4}, {"Long sweep", 3}, {"Beat drop", 4},
        {"Two tone", 8}, {"Bass wah", 4}, {"Soft attack", 2}};
    rig.putEffect(6, mixer::kindOf(TrackFilter{})->usual);
    REQUIRE(rig.shown() == "FX 6 Filter");
    for (const auto& [name, gain] : gains) {
        CAPTURE(name);
        CHECK(rig.preset() == name);
        CHECK(rig.slider("FX 6 Filter Gain").amount() == gain);
        rig.press(arrowOn);
    }
    CHECK(rig.preset() == "Darker"); // Those were all.

    // In a song from before there was a Gain, the same numbers are another sound.
    rig.putEffect(7, TrackFilter{});
    CHECK(rig.slider("FX 7 Filter Gain").amount() == 0);
    CHECK(rig.preset() == "No preset");
}

TEST_CASE("an empty place has no preset to choose")
{
    PresetPage rig;
    rig.press(next);
    REQUIRE(rig.shown() == "FX 6 empty");
    CHECK(rig.preset() == "No preset");
    for (const juce::String& title : {arrowBack, arrowOn, juce::String{"Preset: No preset"}}) {
        CAPTURE(title);
        CHECK_FALSE(find(rig.page, title).isEnabled());
    }
}

TEST_CASE("after a slider has moved, the name stays and says that it is changed, also when the mixer opens again")
{
    PresetPage rig;
    SUBCASE("one from the arrows")
    {
        rig.press(arrowOn);
        rig.press(arrowOn);
        REQUIRE(rig.preset() == "Deep");
        rig.moveSlider("FX 5 Pumper Shape");
        CHECK(rig.preset() == "Deep (changed)");
        rig.openOrCloseMixer();
        rig.openOrCloseMixer();
        CHECK(rig.preset() == "Deep (changed)");

        SUBCASE("a click on it in the list brings it back")
        {
            rig.openList();
            CHECK(rig.lit() == "Deep");
            rig.choose("Deep");
            CHECK(rig.effect() == defaultPreset(Pumper{}, "Deep").settings);
            CHECK(rig.preset() == "Deep");
            rig.undo();
            CHECK(rig.preset() == "Deep (changed)");
        }
        SUBCASE("the arrows go on from it")
        {
            rig.press(arrowOn);
            CHECK(rig.preset() == "Fast");
        }
        SUBCASE("Undo and Redo bring each name back")
        {
            for (const juce::String name : {"Deep", "A little", "On every beat"}) {
                rig.undo();
                CHECK(rig.preset() == name);
            }
            for (const juce::String name : {"A little", "Deep", "Deep (changed)"}) {
                rig.workspace.redo();
                rig.settle();
                CHECK(rig.preset() == name);
            }
        }
    }
    SUBCASE("one that nobody chose, because the effect came with it")
    {
        rig.moveSlider("FX 5 Pumper Depth");
        CHECK(rig.preset() == "On every beat (changed)");
        rig.press(previous);
        rig.press(next);
        CHECK(rig.preset() == "On every beat (changed)");
    }
}

TEST_CASE("a preset of a compressor leaves the track that it listens to alone, but Mix belongs to it")
{
    PresetPage rig;
    const auto names = namesFor(Compressor{});
    auto listening = std::get<Compressor>(defaultPreset(Compressor{}, names[0]).settings);
    listening.sidechain = CompressorSidechain{3};
    rig.putEffect(6, listening);
    CHECK(rig.preset() == names[0]);
    rig.press(arrowOn);
    CHECK(rig.preset() == names[1]);
    auto chosen = std::get<Compressor>(rig.effect(6));
    CHECK(chosen.sidechain == listening.sidechain);

    chosen.sidechain = CompressorSidechain{4};
    rig.putEffect(6, chosen);
    CHECK(rig.preset() == names[1]);
    chosen.mix = CompressorMix{70};
    rig.putEffect(6, chosen);
    CHECK(rig.preset() == names[1] + " (changed)");

    chosen = std::get<Compressor>(defaultPreset(Compressor{}, names[1]).settings);
    chosen.bassCut = CompressorBassCut{120};
    rig.putEffect(6, chosen);
    CHECK(rig.preset() == names[1] + " (changed)");

    chosen = std::get<Compressor>(defaultPreset(Compressor{}, names[1]).settings);
    chosen.autoGain = true;
    rig.putEffect(6, chosen);
    CHECK(rig.preset() == names[1] + " (changed)");
}

TEST_CASE("a preset of a tube drive owns Clean bass and Mode")
{
    PresetPage rig;
    const auto names = namesFor(TubeDrive{});
    auto chosen = std::get<TubeDrive>(defaultPreset(TubeDrive{}, names[0]).settings);
    rig.putEffect(6, chosen);
    CHECK(rig.preset() == names[0]);

    chosen.cleanBass = TubeDriveBass{150};
    rig.putEffect(6, chosen);
    CHECK(rig.preset() == names[0] + " (changed)");

    chosen = std::get<TubeDrive>(defaultPreset(TubeDrive{}, names[0]).settings);
    chosen.mode = TubeDrive::Mode::tape;
    rig.putEffect(6, chosen);
    CHECK(rig.preset() == names[0] + " (changed)");
}

TEST_CASE("a preset of an amp owns Box and Mic")
{
    PresetPage rig;
    const auto names = namesFor(Amp{});
    auto chosen = std::get<Amp>(defaultPreset(Amp{}, names[0]).settings);
    rig.putEffect(6, chosen);
    CHECK(rig.preset() == names[0]);

    chosen.box = Amp::Box::wall;
    rig.putEffect(6, chosen);
    CHECK(rig.preset() == names[0] + " (changed)");

    chosen = std::get<Amp>(defaultPreset(Amp{}, names[0]).settings);
    chosen.mic = Amp::Mic::farRim;
    rig.putEffect(6, chosen);
    CHECK(rig.preset() == names[0] + " (changed)");

    // Changing Box/Mic through the pedal controls marks the preset changed and choosing the preset restores them.
    rig.openList();
    rig.choose(names[0]);
    CHECK(rig.preset() == names[0]);
    rig.pressName();
    rig.slider("FX 6 Amp Box").setValue(3, juce::sendNotificationSync);
    rig.settle();
    CHECK(rig.preset() == names[0] + " (changed)");
    rig.slider("FX 6 Amp Mic").setValue(2, juce::sendNotificationSync);
    rig.settle();
    CHECK(rig.preset() == names[0] + " (changed)");
    rig.openList();
    rig.choose(names[0]);
    CHECK(rig.preset() == names[0]);
    CHECK(std::get<Amp>(rig.effect(6)).box == Amp::Box::standard);
    CHECK(std::get<Amp>(rig.effect(6)).mic == Amp::Mic::nearCenter);
}

TEST_CASE("a preset of a fuzz owns Octave and Starve")
{
    PresetPage rig;
    const auto names = namesFor(Fuzz{});
    auto chosen = std::get<Fuzz>(defaultPreset(Fuzz{}, names[0]).settings);
    rig.putEffect(6, chosen);
    CHECK(rig.preset() == names[0]);

    chosen.octave = FuzzOctave{80};
    rig.putEffect(6, chosen);
    CHECK(rig.preset() == names[0] + " (changed)");

    chosen = std::get<Fuzz>(defaultPreset(Fuzz{}, names[0]).settings);
    chosen.starve = FuzzStarve{75};
    rig.putEffect(6, chosen);
    CHECK(rig.preset() == names[0] + " (changed)");

    rig.putEffect(6, std::get<Fuzz>(defaultPreset(Fuzz{}, names[0]).settings));
    REQUIRE(rig.preset() == names[0]);
    rig.moveSlider("FX 6 Fuzz Octave");
    CHECK(rig.preset() == names[0] + " (changed)");
    CHECK(std::get<Fuzz>(rig.effect(6)).octave.value() > 0);
    rig.moveSlider("FX 6 Fuzz Starve");
    CHECK(rig.preset() == names[0] + " (changed)");
    CHECK(std::get<Fuzz>(rig.effect(6)).starve.value() > 0);
    rig.openList();
    rig.choose(names[0]);
    CHECK(rig.preset() == names[0]);
    CHECK(std::get<Fuzz>(rig.effect(6)).octave == FuzzOctave{0});
    CHECK(std::get<Fuzz>(rig.effect(6)).starve == FuzzStarve{0});
    rig.undo();
    CHECK(rig.preset() == names[0] + " (changed)");
    CHECK(std::get<Fuzz>(rig.effect(6)).starve.value() > 0);
}

TEST_CASE("a preset of a tremolo owns Steps, pattern length, and step levels")
{
    PresetPage rig;
    const auto names = namesFor(Tremolo{});
    auto chosen = std::get<Tremolo>(defaultPreset(Tremolo{}, names[0]).settings);
    rig.putEffect(6, chosen);
    CHECK(rig.preset() == names[0]);

    chosen.useSteps = true;
    rig.putEffect(6, chosen);
    CHECK(rig.preset() == names[0] + " (changed)");

    chosen = std::get<Tremolo>(defaultPreset(Tremolo{}, names[0]).settings);
    chosen.patternLength = TremoloPatternLength::of12;
    rig.putEffect(6, chosen);
    CHECK(rig.preset() == names[0] + " (changed)");

    chosen = std::get<Tremolo>(defaultPreset(Tremolo{}, names[0]).settings);
    chosen.stepLevels[0] = TremoloStepLevel{25};
    rig.putEffect(6, chosen);
    CHECK(rig.preset() == names[0] + " (changed)");
}

TEST_CASE("a preset of a pumper leaves the track that it listens to alone, but Bass only belongs to it")
{
    PresetPage rig;
    const auto names = namesFor(Pumper{});
    auto listening = std::get<Pumper>(defaultPreset(Pumper{}, names[0]).settings);
    listening.sidechain = Sidechain{3};
    rig.putEffect(6, listening);
    CHECK(rig.preset() == names[0]);
    rig.press(arrowOn);
    CHECK(rig.preset() == names[1]);
    auto chosen = std::get<Pumper>(rig.effect(6));
    CHECK(chosen.sidechain == listening.sidechain);

    chosen.sidechain = Sidechain{4};
    rig.putEffect(6, chosen);
    CHECK(rig.preset() == names[1]);
    chosen.bassOnly = PumperBass{200};
    rig.putEffect(6, chosen);
    CHECK(rig.preset() == names[1] + " (changed)");
}

TEST_CASE("a preset of a gate leaves the track that it listens to alone, but Range belongs to it")
{
    PresetPage rig;
    const auto names = namesFor(Gate{});
    auto listening = std::get<Gate>(defaultPreset(Gate{}, names[0]).settings);
    listening.sidechain = Sidechain{3};
    rig.putEffect(6, listening);
    CHECK(rig.preset() == names[0]);
    rig.press(arrowOn);
    CHECK(rig.preset() == names[1]);
    auto chosen = std::get<Gate>(rig.effect(6));
    CHECK(chosen.sidechain == listening.sidechain);

    chosen.sidechain = Sidechain{4};
    rig.putEffect(6, chosen);
    CHECK(rig.preset() == names[1]);
    chosen.range = GateRange{12};
    rig.putEffect(6, chosen);
    CHECK(rig.preset() == names[1] + " (changed)");
}

TEST_CASE("another effect in the same place starts without the preset of the one before")
{
    PresetPage rig;
    rig.press(arrowOn);
    rig.moveSlider("FX 5 Pumper Shape");
    REQUIRE(rig.preset() == "A little (changed)");
    rig.putEffect(5, Reverb{.length = ReverbLength{4200}});
    CHECK(rig.preset() == "No preset");
    rig.undo();
    CHECK(rig.preset() == "A little (changed)");
}

TEST_CASE("the list stands in the place of the effects, has only the presets for this kind, and stays open")
{
    PresetPage rig;
    rig.openList();
    CHECK_FALSE(rig.shelf().isVisible());
    CHECK(rig.list().getBounds() == rig.shelf().getBounds());
    CHECK(rig.namesInList() == namesFor(Pumper{}));
    CHECK(rig.lit() == "On every beat");
    for (const juce::String name : {"Slow swell", "Deep"}) {
        rig.choose(name);
        CHECK(rig.effect() == defaultPreset(Pumper{}, name).settings);
        CHECK(rig.preset() == name);
        CHECK(rig.lit() == name);
        CHECK(rig.isListOpen());
    }
    rig.press(arrowOn);
    CHECK(rig.lit() == "Fast");

    SUBCASE("a click on the one that is there changes nothing, not even for Undo")
    {
        rig.choose("Fast");
        rig.undo();
        CHECK(rig.preset() == "Deep");
    }
    SUBCASE("a change from elsewhere shows in the list")
    {
        rig.undo();
        CHECK(rig.lit() == "Deep");
        rig.undo();
        CHECK(rig.lit() == "Slow swell");
        CHECK(rig.isListOpen());
    }
}

TEST_CASE("a click on the preset that a new effect comes with leaves nothing for Undo")
{
    PresetPage rig;
    rig.openList();
    REQUIRE(rig.lit() == "On every beat"); // By its settings, because nobody has chosen it.
    rig.choose("On every beat");
    rig.undo();
    CHECK(rig.shown() == "FX 5 empty");
}

TEST_CASE("four ways lead from the list back to the effects")
{
    PresetPage rig;
    rig.openList();
    SUBCASE("its button")
    {
        rig.clickAt(rig.wayBack(), rig.wayBack().getLocalBounds().toFloat().getCentre());
    }
    SUBCASE("Escape, which leaves the mixer open")
    {
        rig.type(juce::KeyPress::escapeKey);
    }
    SUBCASE("the name of the preset")
    {
        rig.pressName();
    }
    SUBCASE("the name of the effect")
    {
        rig.press("Effect: FX 5 Dolphin Jumper (Pumper)");
    }
    rig.settle();
    REQUIRE(rig.isPanelOpen());
    CHECK_FALSE(rig.isListOpen());
    CHECK(rig.shelf().isVisible());
    CHECK(rig.shown() == "FX 5 Pumper");
}

TEST_CASE("the open list goes along to the next effect, and closes where it would be about nothing")
{
    PresetPage rig;
    rig.openList();
    SUBCASE("another kind")
    {
        rig.press(previous);
        REQUIRE(rig.shown() == "FX 4 EQ");
        CHECK(rig.isListOpen());
        CHECK(rig.namesInList() == namesFor(Eq{}));
        CHECK(rig.lit() == "Flat");
        rig.choose("Warmer");
        CHECK(rig.effect(4) == defaultPreset(Eq{}, "Warmer").settings);
        CHECK(rig.effect(5) == Effect{Pumper{}});
    }
    SUBCASE("an empty place")
    {
        rig.press(next);
        CHECK_FALSE(rig.isListOpen());
        CHECK(rig.shelf().isVisible());
    }
    SUBCASE("the effect goes away")
    {
        rig.putEffect(5, NoEffect{});
        CHECK_FALSE(rig.isListOpen());
        CHECK(rig.shelf().isVisible());
    }
    SUBCASE("another song")
    {
        auto other = rig.app.editor.song();
        other.identity = Identity{};
        REQUIRE(rig.workspace.openSong(other).ok());
        rig.settle();
        CHECK_FALSE(rig.isListOpen());
        CHECK(rig.shelf().isVisible());
    }
    SUBCASE("a name beside the sends")
    {
        rig.press("Show FX 2 Hot Toad (Filter)");
        CHECK_FALSE(rig.isListOpen());
        CHECK(rig.shown() == "FX 2 Filter");
    }
}

TEST_CASE("an effect of Master has presets, too, and those in the rack stay as they are")
{
    PresetPage rig;
    const auto rack = rig.app.editor.song().effects;
    rig.putOnMaster(3, Compressor{});
    REQUIRE(rig.shown() == "Master 3 Compressor");
    CHECK(rig.preset() == "Even out");
    rig.press(arrowOn);
    CHECK(rig.preset() == "A little");
    rig.openList();
    CHECK(rig.namesInList() == namesFor(Compressor{}));
    rig.choose("Punch");
    CHECK(rig.app.editor.song().masterEffects[2] == defaultPreset(Compressor{}, "Punch").settings);
    CHECK(rig.app.editor.song().effects == rack);
    CHECK(rig.lit() == "Punch");

    rig.press("Show Master 3 Shark Bite (Compressor)");
    CHECK_FALSE(rig.isListOpen());
    CHECK(rig.preset() == "Punch");
}

TEST_CASE("an effect of four tracks has presets, too, and those of the other racks stay as they are")
{
    PresetPage rig;
    const Song before = rig.app.editor.song();
    const int place = firstPlaceOf(Rack::group4) + 3;
    rig.putAt(place, Compressor{});
    REQUIRE(rig.shown() == "Tracks 13-16 FX 4 Compressor");
    CHECK(rig.preset() == "Even out");
    rig.press(arrowOn);
    CHECK(rig.preset() == "A little");
    rig.openList();
    CHECK(rig.namesInList() == namesFor(Compressor{}));
    const auto& heading = rig.heading();
    CHECK(heading.getText() == "For Shark Bite (Compressor)");
    CHECK(juce::GlyphArrangement::getStringWidthInt(heading.getFont(), heading.getText()) < heading.getWidth());
    rig.choose("Punch");
    CHECK(rig.lit() == "Punch");
    rig.press("Tracks 13-16 rack");
    CHECK_FALSE(rig.isListOpen());
    CHECK(rig.preset() == "Punch");

    Song expected = before;
    effectAt(expected, place) = defaultPreset(Compressor{}, "Punch").settings;
    CHECK(rig.app.editor.song() == expected);
    rig.undo();
    CHECK(rig.preset() == "A little");
}

TEST_CASE("Undo of the first preset leaves an effect without one as it was, also its name")
{
    PresetPage rig;
    rig.putEffect(7, Pumper{.depth = PumperDepth{42}});
    REQUIRE(rig.preset() == "No preset");
    rig.openList();
    rig.choose("Deep");
    CHECK(rig.preset() == "Deep");
    rig.undo();
    CHECK(rig.preset() == "No preset");
}

TEST_CASE("the buttons of the racks stand beside the list, and each of them leads back to the effects")
{
    PresetPage rig;
    rig.openList();
    const auto& ofMaster = find(rig.page, "Master rack");
    REQUIRE(ofMaster.isShowing());
    CHECK_FALSE(rig.page.getLocalArea(&ofMaster, ofMaster.getLocalBounds())
                    .intersects(rig.page.getLocalArea(&rig.list(), rig.list().getLocalBounds())));
    SUBCASE("another rack")
    {
        rig.press("Master rack");
        CHECK(rig.shown() == "Master 1 EQ");
    }
    SUBCASE("the same rack")
    {
        rig.press("FX 1-8 rack");
        CHECK(rig.shown() == "FX 5 Pumper");
    }
    CHECK_FALSE(rig.isListOpen());
    CHECK(rig.shelf().isVisible());
}

TEST_CASE("another song that comes into view leaves the presets of the one before as they were")
{
    PresetPage rig;
    rig.moveSlider("FX 5 Pumper Depth");
    REQUIRE(rig.preset() == "On every beat (changed)");
    const auto first = rig.app.editor.song();
    auto other = first;
    other.identity = Identity{};
    other.effects[4] = defaultPreset(Pumper{}, "Fast").settings;
    rig.openList();
    REQUIRE(rig.workspace.openSong(other).ok());
    rig.settle();
    CHECK(rig.shown() == "FX 1 Delay");
    REQUIRE(rig.workspace.openSong(first).ok());
    rig.settle();
    CHECK(rig.preset() == "On every beat (changed)");
}

TEST_CASE("below the large picture of an EQ, the list takes only the place of the pedals")
{
    PresetPage rig;
    find(rig.page, "Edit FX 4").onClick();
    rig.settle();
    REQUIRE(rig.shown() == "FX 4 EQ");
    REQUIRE(rig.all<mixer::EqCurve>().size() == 1);
    auto& gain = rig.slider("FX 4 EQ Band 1 Gain");
    REQUIRE(gain.isShowing());

    rig.openList();
    CHECK(rig.all<mixer::EqCurve>().front()->isShowing());
    CHECK_FALSE(gain.isShowing());
    rig.choose("More bass");
    CHECK(rig.effect(4) == defaultPreset(Eq{}, "More bass").settings);
    CHECK(rig.all<mixer::EqCurve>().size() == 1);

    rig.type(juce::KeyPress::escapeKey);
    rig.settle();
    CHECK_FALSE(rig.isListOpen());
    CHECK(rig.all<mixer::EqCurve>().size() == 1);
    CHECK(gain.isShowing());
    rig.type(juce::KeyPress::escapeKey);
    rig.settle();
    CHECK(rig.all<mixer::EqCurve>().empty());
    CHECK(rig.isPanelOpen());
}

TEST_CASE("an armed note cannot hold a preset, so choosing one says why and changes nothing")
{
    PresetPage rig;
    rig.workspace.showSide(PatternSide::automation);
    rig.workspace.putAutomationNote({5, 0});
    rig.workspace.setArmed(true);
    REQUIRE(rig.workspace.isArmed());
    rig.settle();
    const auto before = rig.app.editor.song();
    Ear ear{rig.workspace};
    SUBCASE("with an arrow")
    {
        rig.press(arrowOn);
    }
    SUBCASE("in the list")
    {
        rig.openList();
        rig.choose("Deep");
        CHECK(rig.lit() == "On every beat");
    }
    CHECK(rig.app.editor.song() == before);
    CHECK(rig.preset() == "On every beat");
    CHECK(ear.message == "An automation note cannot change this. Switch Write off first.");
}

TEST_CASE("while a finger holds the grid, another one cannot choose a preset")
{
    PresetPage rig;
    rig.workspace.setDragging(true);
    rig.press(arrowOn);
    CHECK(rig.effect() == Effect{Pumper{}});
    CHECK(rig.preset() == "On every beat");
    rig.workspace.setDragging(false);
    rig.press(arrowOn);
    CHECK(rig.preset() == "A little");
}

TEST_CASE("the keyboard goes to the name of the preset when what it was on is hidden")
{
    PresetPage rig;
    const auto hasIt = [&] { return find(rig.page, "Preset: " + rig.preset()).hasKeyboardFocus(false); };
    auto& depth = rig.slider("FX 5 Pumper Depth");
    depth.grabKeyboardFocus();
    REQUIRE(depth.hasKeyboardFocus(true));
    find(rig.page, "Preset: On every beat").onClick();
    REQUIRE(rig.isListOpen());
    CHECK(hasIt());

    rig.wayBack().grabKeyboardFocus();
    REQUIRE(rig.wayBack().hasKeyboardFocus(false));
    rig.type(juce::KeyPress::returnKey);
    REQUIRE_FALSE(rig.isListOpen());
    CHECK(hasIt());
}

TEST_CASE("Crusher keeps Usual first and renders distinct presets with finite balanced audio")
{
    const auto& presets = mixer::defaultPresetsFor(Crusher{});
    REQUIRE_FALSE(presets.empty());
    CHECK(presets.front().name == "Usual");
    CHECK(presets.front().purpose == "As the effect comes into the rack");
    CHECK(presets.front().settings == Effect{Crusher{}});

    std::set<int> bitsSeen, ratesSeen, jittersSeen, tonesSeen, volumesSeen;
    bool hasCleanBassOn = false, hasCleanBassOff = false;
    for (size_t i = 0; i < presets.size(); ++i) {
        CAPTURE(presets[i].name);
        REQUIRE(std::holds_alternative<Crusher>(presets[i].settings));
        const auto& crusher = std::get<Crusher>(presets[i].settings);
        bitsSeen.insert(crusher.bits.value());
        ratesSeen.insert(crusher.rate.value());
        jittersSeen.insert(crusher.jitter.value());
        tonesSeen.insert(crusher.tone.value());
        volumesSeen.insert(crusher.volume.value());
        hasCleanBassOn = hasCleanBassOn || crusher.cleanBass.has_value();
        hasCleanBassOff = hasCleanBassOff || !crusher.cleanBass.has_value();
        for (size_t j = i + 1; j < presets.size(); ++j)
            CHECK_FALSE(mixer::haveSameSettings(presets[i].settings, presets[j].settings));
    }
    CHECK(bitsSeen.size() >= 4);
    CHECK(ratesSeen.size() >= 5);
    CHECK(jittersSeen.size() >= 4);
    CHECK(tonesSeen.size() >= 5);
    CHECK(volumesSeen.size() >= 2);
    CHECK(hasCleanBassOn);
    CHECK(hasCleanBassOff);

    PresetPage rig;
    rig.putEffect(6, Crusher{});
    REQUIRE(rig.shown() == "FX 6 Crusher");
    for (const auto& preset : presets) {
        CAPTURE(preset.name);
        CHECK(rig.preset() == juce::String{preset.name});
        CHECK(mixer::haveSameSettings(rig.effect(6), preset.settings));
        rig.press(arrowOn);
    }
    CHECK(rig.preset() == "Usual");

    constexpr double sampleRate = 48000.0;
    constexpr int totalFrames = 24000;
    constexpr int settleFrames = 4800;
    std::vector<float> dry(static_cast<size_t>(totalFrames));
    for (int frame = 0; frame < totalFrames; ++frame) {
        const double t = static_cast<double>(frame) / sampleRate;
        const double sample = 0.45 * std::sin(2.0 * std::numbers::pi * 80.0 * t) +
                              0.30 * std::sin(2.0 * std::numbers::pi * 330.0 * t) +
                              0.18 * std::sin(2.0 * std::numbers::pi * 1180.0 * t) +
                              0.10 * std::sin(2.0 * std::numbers::pi * 3400.0 * t);
        dry[static_cast<size_t>(frame)] = static_cast<float>(sample * 0.5 * fullLevel);
    }

    const auto rmsOf = [](const std::vector<float>& buffer, int from) {
        double sum = 0.0;
        const auto start = static_cast<size_t>(from);
        for (size_t i = start; i < buffer.size(); ++i)
            sum += static_cast<double>(buffer[i]) * static_cast<double>(buffer[i]);
        return std::sqrt(sum / static_cast<double>(buffer.size() - start));
    };
    const double dryRms = rmsOf(dry, settleFrames);
    REQUIRE(dryRms > 0.0);

    std::vector<std::vector<float>> rendered;
    rendered.reserve(presets.size());
    for (const auto& preset : presets) {
        CAPTURE(preset.name);
        CrusherEffect effect(sampleRate);
        std::array<std::vector<float>, trackCount> lefts, rights;
        for (size_t track = 0; track < trackCount; ++track) {
            lefts[track].assign(static_cast<size_t>(totalFrames), 0.0f);
            rights[track].assign(static_cast<size_t>(totalFrames), 0.0f);
        }
        lefts[0] = dry;
        rights[0] = dry;

        CrusherEffect::Amounts amounts{};
        amounts[0] = HeardValue{1.0f};
        effect.follow(asHeard(std::get<Crusher>(preset.settings)), amounts);

        constexpr int blockSize = 480;
        for (int start = 0; start < totalFrames; start += blockSize) {
            const int frames = std::min(blockSize, totalFrames - start);
            TrackBlocks blocks{};
            for (size_t track = 0; track < trackCount; ++track)
                blocks[track] = {std::span<float>(lefts[track]).subspan(static_cast<size_t>(start),
                                                                        static_cast<size_t>(frames)),
                                 std::span<float>(rights[track]).subspan(static_cast<size_t>(start),
                                                                         static_cast<size_t>(frames))};
            effect.letThrough(blocks);
        }

        CHECK(std::ranges::all_of(lefts[0], [](float sample) { return std::isfinite(sample); }));
        float peak = 0.0f;
        for (const float sample : lefts[0])
            peak = std::max(peak, std::abs(sample));
        const double wetRms = rmsOf(lefts[0], settleFrames);
        const double gainDb = 20.0 * std::log10(wetRms / dryRms);
        CAPTURE(gainDb);
        CAPTURE(peak);
        CHECK(gainDb > -8.0);
        CHECK(gainDb < 6.0);
        CHECK(peak < 2.0f * fullLevel);
        rendered.push_back(std::move(lefts[0]));
    }

    for (size_t i = 0; i < rendered.size(); ++i)
        for (size_t j = i + 1; j < rendered.size(); ++j) {
            CAPTURE(presets[i].name);
            CAPTURE(presets[j].name);
            double diffSum = 0.0;
            for (size_t frame = static_cast<size_t>(settleFrames); frame < static_cast<size_t>(totalFrames); ++frame) {
                const double diff = static_cast<double>(rendered[i][frame] - rendered[j][frame]);
                diffSum += diff * diff;
            }
            const double diffRms = std::sqrt(diffSum / static_cast<double>(totalFrames - settleFrames));
            CHECK(diffRms > 0.01 * dryRms);
        }
}

TEST_CASE("Final Bell II presets include both shift directions and note tracking")
{
    REQUIRE(namesFor(RingMod{}).contains("In-Tune Harmonics"));
    CHECK(std::get<RingMod>(defaultPreset(RingMod{}, "In-Tune Harmonics").settings).followNotes);
    CHECK(std::get<RingMod>(defaultPreset(RingMod{}, "Shift Up").settings).direction == RingMod::Direction::up);
    CHECK(std::get<RingMod>(defaultPreset(RingMod{}, "Deep Shift Down").settings).direction == RingMod::Direction::down);
}

TEST_CASE("4xAA presets cover five speakers and failing batteries")
{
    const TinySpeaker pedal;
    const auto preset = [&](const char* name) { return std::get<TinySpeaker>(defaultPreset(pedal, name).settings); };
    CHECK(preset("Pocket Radio") == pedal);
    CHECK(preset("Telephone Call").speaker == TinySpeaker::Speaker::phone);
    CHECK(preset("Plastic Toy").speaker == TinySpeaker::Speaker::toy);
    CHECK(preset("Late Night TV").speaker == TinySpeaker::Speaker::oldTv);
    CHECK(preset("Street Megaphone").speaker == TinySpeaker::Speaker::megaphone);
    CHECK(preset("Dying Batteries").battery.value() < 20);
    CHECK(preset("Broken Handheld").noise.value() > 0);
}

TEST_CASE("Fry Switch presets include a manual trigger and a backwards chop")
{
    REQUIRE(namesFor(Stutter{}).contains("Manual Hold"));
    CHECK(std::get<Stutter>(defaultPreset(Stutter{}, "Manual Hold").settings).every == StutterEvery{0});
    const auto chop = std::get<Stutter>(defaultPreset(Stutter{}, "Reverse Chop").settings);
    CHECK(chop.reverse);
    CHECK(chop.chop);
}

TEST_CASE("Couch Co-Op presets include single-voice vibrato and a wide ensemble")
{
    const auto names = namesFor(Chorus{});
    REQUIRE_FALSE(names.isEmpty());
    CHECK(names[0] == "Classic");
    const auto vibrato = std::get<Chorus>(defaultPreset(Chorus{}, "Vibrato").settings);
    CHECK(vibrato.voices == ChorusVoices{1});
    CHECK(vibrato.mix == ChorusMix{100});
    CHECK(std::get<Chorus>(defaultPreset(Chorus{}, "Wide Ensemble").settings).voices == ChorusVoices{8});
    PresetPage rig;
    rig.putEffect(5, Chorus{});
    rig.press(arrowOn);
    CHECK(rig.preset() == "Warm 80s");
    CHECK(std::get<Chorus>(rig.effect()).warm);
    rig.undo();
    CHECK(rig.effect() == Effect{Chorus{}});
}

TEST_CASE("Astro-Matic presets include a tape null, hollow feedback and a synced sweep")
{
    const auto pedal = [](const char* name) { return std::get<Flanger>(defaultPreset(Flanger{}, name).settings); };
    CHECK(pedal("Through-Zero Tape").throughZero);
    CHECK(pedal("Through-Zero Tape").feedback == FlangerFeedback{0});
    CHECK(pedal("Hollow Metallic").feedback.value() < 0);
    CHECK(pedal("Slow Sweep").sync);
}

TEST_CASE("The Bubbler presets span shellac to clean vinyl")
{
    REQUIRE(mixer::kindOf(Vinyl{}) != nullptr);
    CHECK(std::get<Vinyl>(defaultPreset(Vinyl{}, "1920s Shellac").settings).year.value() == 1920);
    CHECK(std::get<Vinyl>(defaultPreset(Vinyl{}, "Clean 1990").settings).year.value() == 1990);
}

TEST_CASE("Rising Stutter describes the fixed pitch of its swelling repeats")
{
    const auto& preset = defaultPreset(Stutter{}, "Rising Stutter");
    const auto& settings = std::get<Stutter>(preset.settings);
    CHECK(settings.pitch == StutterPitch{2});
    CHECK(settings.fade == StutterFade{50});
    CHECK(preset.purpose == "Repeat two semitones above the original and swell");
}
