// Presets for the effects: those that come with the app, their name and arrows in the row, and the list of all.

#include "EffectBarPage.h"
#include "mixer/EqCurve.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
const juce::String arrowBack = "Previous preset", arrowOn = "Next preset";

// The mixer with a Pumper in FX 5, which the row shows.
struct PresetPage : BarPage {
    PresetPage()
    {
        putEffect(5, Pumper{});
        REQUIRE(shown() == "FX 5 Pumper");
    }

    const Effect& effect(int place = 5) const { return app.editor.song().effects.at(static_cast<size_t>(place - 1)); }
    juce::String preset() { return inRowAfter("Preset: "); }
    void press(const juce::String& title)
    {
        clickButton(title);
        settle();
    }
    void undo()
    {
        workspace.undo();
        settle();
    }
    void moveSlider(const juce::String& name)
    {
        slider(name).grabKeyboardFocus();
        type(juce::KeyPress::upKey);
        settle();
    }

    mixer::EffectPresetList& list() { return *all<mixer::EffectPresetList>().front(); }
    bool isListOpen() { return list().isShowing(); }
    void pressName() { press("Preset: " + preset()); }
    void openList()
    {
        pressName();
        REQUIRE(isListOpen());
    }

    // The buttons in the list, without its folders.
    const ButtonShelf::Buttons& inList()
    {
        const ButtonShelf* last = nullptr;
        for (auto* child : list().getChildren())
            if (const auto* found = dynamic_cast<ButtonShelf*>(child))
                last = found;
        REQUIRE(last != nullptr);
        return last->all();
    }
    juce::StringArray namesInList()
    {
        juce::StringArray names;
        for (const auto& button : inList())
            names.add(button->getButtonText());
        return names;
    }
    juce::String lit()
    {
        juce::StringArray names;
        for (const auto& button : inList())
            if (button->getToggleState())
                names.add(button->getButtonText());
        return names.joinIntoString(" and ");
    }
    void choose(const juce::String& name)
    {
        for (const auto& button : inList())
            if (button->getButtonText() == name) {
                clickAt(*button, button->getLocalBounds().toFloat().getCentre());
                return settle();
            }
        FAIL("The list has no ", name);
    }
    const juce::Label& heading()
    {
        for (const auto* child : list().getChildren())
            if (const auto* label = dynamic_cast<const juce::Label*>(child))
                return *label;
        throw std::runtime_error("The list has no heading");
    }
    juce::TextButton& wayBack()
    {
        for (auto* button : all<juce::TextButton>())
            if (button->getButtonText() == "Back to the pedals")
                return *button;
        FAIL("The list has no way back");
        std::abort();
    }
};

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

TEST_CASE("each kind of effect comes with some presets, all different, and the first is how it comes into the rack")
{
    for (const auto& kind : mixer::effectKinds()) {
        CAPTURE(kind.name);
        const auto& presets = mixer::defaultPresetsFor(kind.usual);
        REQUIRE_FALSE(presets.empty());
        CHECK((presets.size() == 1 || presets.size() >= 4)); // A kind that is new starts with one.
        CHECK(presets.size() <= 8);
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
            for (const auto& row : kind.rows)
                for (const auto& setting : row.settings) {
                    CAPTURE(setting.name);
                    auto byHand = preset.settings;
                    setting.write(byHand, setting.read(preset.settings));
                    CHECK(byHand == preset.settings); // Its slider can stand there.
                }
        }
    }
    CHECK(mixer::defaultPresetsFor(NoEffect{}).empty());
}

TEST_CASE("the arrows go through all presets in turn, each is one step for Undo, and On stays as it is")
{
    PresetPage rig;
    for (const bool isOn : {true, false}) {
        CAPTURE(isOn);
        if (!isOn)
            rig.press("FX 5 on");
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
        CHECK(rig.preset() == "Half time");
    }
    SUBCASE("the list has none lit")
    {
        rig.openList();
        CHECK(rig.lit().isEmpty());
    }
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
        rig.press("Effect: FX 5 Pumper");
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
        rig.press("Show FX 2");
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

    rig.press("Show Master 3 Compressor");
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
    CHECK(heading.getText() == "For 13-16 FX 4 Compressor");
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
        CHECK(rig.shown() == "Master 1 empty");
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
    CHECK(ear.message == "An automation note cannot change this. Switch Armed off first.");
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
