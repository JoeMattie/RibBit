// The person's own presets for effects: Save and Save as in the row, and their folders in the list.

#include "../ReadInFull.h"
#include "../TimeGoesBy.h"
#include "PresetPage.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
using Own = OwnPresetOf<NamedEffect>;

Own own(const char* name, int depth, const char* folder = "")
{
    return {{name, Pumper{.depth = PumperDepth{depth}}}, folder};
}

// Two own presets for a Pumper, and one in a folder of its own. The Pumper in FX 5 is as it came into the rack.
struct SavingPage : PresetPage {
    SavingPage()
    {
        REQUIRE(kept().save(own("Soft", 20)));
        REQUIRE(kept().save(own("Hard", 90)));
        REQUIRE(kept().save(own("Tour", 60, "Live")));
        settle();
    }

    OwnEffects::List& kept(const Effect& kind = Pumper{}) { return app.ownEffects.of(kind); }
    OwnPresetNumber numberOf(const std::string& name, const Effect& kind = Pumper{})
    {
        const auto& all = kept(kind).all();
        const auto found = std::ranges::find_if(all, [&](const Own& preset) { return preset.sound.name == name; });
        REQUIRE(found != all.end());
        return found->number;
    }
    // In the order in which they were saved, such as "Soft 20, Live/Tour 60".
    juce::String shownKept()
    {
        auto presets = kept().all();
        std::ranges::sort(presets, {}, &Own::number);
        juce::StringArray all;
        for (const auto& preset : presets)
            all.add((preset.folder.empty() ? "" : toText(preset.folder) + "/") + toText(preset.sound.name) + " " +
                    juce::String{std::get<Pumper>(preset.sound.settings).depth.value()});
        return all.joinIntoString(", ");
    }

    juce::TextEditor* line()
    {
        for (auto* editor : all<juce::TextEditor>())
            if (editor->isShowing() && editor->getTitle().startsWith("Name of the "))
                return editor;
        return nullptr;
    }
    juce::String typed()
    {
        auto* const now = line();
        return now == nullptr ? juce::String{"no line"} : now->getText();
    }
    void typeName(const juce::String& name)
    {
        REQUIRE(line() != nullptr);
        line()->setText(name);
        settle();
    }
    void pressWord(const juce::String& word)
    {
        auto* const button = wordButton(word);
        REQUIRE_MESSAGE(button != nullptr, "No button says ", word);
        clickAt(*button, button->getLocalBounds().toFloat().getCentre());
        settle();
    }
    // The one in the row, and not the one of the song.
    void save() { press("Save preset"); }
    void saveAs() { press("Save preset as"); }
    void acceptLine()
    {
        type(juce::KeyPress::returnKey);
        settle();
    }
    void pickOwn(const juce::String& name, const juce::String& folder = "My presets")
    {
        if (!isListOpen())
            openList();
        pressWord(folder);
        choose(name);
        REQUIRE(preset() == name);
    }
    int depth() const { return std::get<Pumper>(effect()).depth.value(); }
    void moveDepth()
    {
        if (isListOpen()) {
            wayBack().onClick();
            settle();
        }
        const auto before = depth();
        moveSlider("FX 5 Pumper Depth");
        REQUIRE(depth() != before);
    }
};
const juce::String asIs = "Soft 20, Hard 90, Live/Tour 60";
} // namespace

TEST_CASE("Save on one of Defaults asks for a name, and the preset goes into My presets")
{
    SavingPage rig;
    rig.press(arrowOn);
    REQUIRE(rig.preset() == "A little");
    CHECK_FALSE(find(rig.page, "Save preset").isEnabled()); // Nothing has changed.
    rig.moveDepth();
    const auto depth = rig.depth();
    rig.save();
    CHECK(rig.typed() == "A little 1");
    CHECK(rig.isListOpen());
    CHECK(rig.wordButton("My presets")->getToggleState());
    CHECK(rig.shownKept() == asIs);

    SUBCASE("Return keeps it")
    {
        rig.acceptLine();
        CHECK(rig.typed() == "no line");
        CHECK(rig.shownKept() == asIs + ", A little 1 " + juce::String{depth});
        CHECK(rig.preset() == "A little 1");
        CHECK(rig.depth() == depth);
        CHECK_FALSE(rig.isListOpen());
        rig.undo();
        CHECK(rig.preset() == "A little (changed)");
        CHECK(rig.depth() == depth);
    }
    SUBCASE("in another folder, which takes one more press")
    {
        rig.pressWord("Live");
        rig.typeName("Stage");
        rig.acceptLine();
        CHECK(rig.shownKept() == asIs + ", Live/Stage " + juce::String{depth});
        CHECK(rig.preset() == "Stage");
    }
    SUBCASE("Escape keeps nothing")
    {
        rig.type(juce::KeyPress::escapeKey);
        rig.settle();
        CHECK(rig.typed() == "no line");
        CHECK(rig.shownKept() == asIs);
        CHECK(rig.preset() == "A little (changed)");
    }
    SUBCASE("the name was not meant for another effect")
    {
        rig.press(previous);
        CHECK(rig.typed() == "no line");
        CHECK(rig.shownKept() == asIs);
    }
}

TEST_CASE("Save writes into the own preset that was picked, without a question and without a step for Undo")
{
    SavingPage rig;
    rig.pickOwn("Hard");
    CHECK(rig.depth() == 90);
    rig.moveDepth();
    REQUIRE(rig.preset() == "Hard (changed)");
    const auto depth = rig.depth();
    Ear ear{rig.workspace};
    rig.save();
    CHECK(rig.typed() == "no line");
    CHECK(rig.shownKept() == "Soft 20, Hard " + juce::String{depth} + ", Live/Tour 60");
    CHECK(rig.preset() == "Hard");
    CHECK(ear.message == juce::String::fromUTF8("Saved “Hard” in My presets."));

    SUBCASE("and again after Undo of the slider")
    {
        rig.undo();
        CHECK(rig.preset() == "Hard (changed)");
        rig.save();
        CHECK(rig.typed() == "no line");
        CHECK(rig.shownKept() == asIs);
    }
    SUBCASE("but before the choice, another one is in use, and Save asks")
    {
        rig.undo();
        rig.undo();
        CHECK(rig.preset() == "On every beat");
        rig.moveDepth();
        rig.save();
        CHECK(rig.typed() == "On every beat 1");
        CHECK(rig.shownKept() == "Soft 20, Hard " + juce::String{depth} + ", Live/Tour 60");
    }
}

TEST_CASE("Save asks when nobody has picked the preset, or when something else is in it now")
{
    SavingPage rig;
    // In here, so that each of these answers comes after each of the reasons below.
    const auto saveAndAnswer = [&](const juce::String& why) {
        rig.moveDepth();
        const auto depth = rig.depth();
        const auto before = rig.shownKept();
        Ear ear{rig.workspace};
        rig.save();
        CHECK(rig.typed() == "Hard");
        CHECK(rig.shownKept() == before);
        CHECK(ear.message == juce::String::fromUTF8("“Hard” in My presets") + why + " Choose a name for yours.");

        SUBCASE("Return does not replace it")
        {
            rig.acceptLine();
            CHECK(rig.typed() == "Hard");
            CHECK(rig.shownKept() == before);
        }
        SUBCASE("a press on Replace does, and from then on Save does not ask")
        {
            letTimeGoBy(1100); // So that the press was meant.
            rig.pressWord("Replace");
            CHECK(rig.typed() == "no line");
            CHECK(rig.shownKept() == "Soft 20, Hard " + juce::String{depth} + ", Live/Tour 60");
            rig.moveDepth();
            rig.save();
            CHECK(rig.typed() == "no line");
            CHECK(rig.shownKept() == "Soft 20, Hard " + juce::String{rig.depth()} + ", Live/Tour 60");
        }
        SUBCASE("another name keeps both")
        {
            rig.typeName("Harder");
            rig.acceptLine();
            CHECK(rig.shownKept() == before + ", Harder " + juce::String{depth});
            CHECK(rig.preset() == "Harder");
        }
    };
    SUBCASE("an effect that only has the same settings")
    {
        rig.putEffect(5, Pumper{.depth = PumperDepth{90}});
        REQUIRE(rig.preset() == "Hard");
        saveAndAnswer(" may be another preset.");
    }
    SUBCASE("somebody has saved something else in it")
    {
        rig.pickOwn("Hard");
        REQUIRE(rig.kept().replace(rig.numberOf("Hard"), own("Hard", 80)));
        rig.kept().changes.sendChangeMessage(); // As the list of the files does when somebody else has saved.
        rig.settle();
        REQUIRE(rig.preset() == "Hard (changed)");
        saveAndAnswer(" has changed.");
    }
}

TEST_CASE("everything that the line for a name says can be read, above all that a preset would be replaced")
{
    SavingPage rig;
    rig.saveAs();
    rig.typeName("Hard");
    juce::Label* message = nullptr;
    for (auto* child : rig.line()->getParentComponent()->getChildren())
        if (auto* label = dynamic_cast<juce::Label*>(child))
            message = label;
    REQUIRE(message != nullptr);
    CHECK(message->getText() == "This folder already has a preset with this name. This replaces it.");
    CHECK(isReadInFull(*message));
    for (const auto* text :
         {"No folder for presets. They are gone when RibBit closes.",
          "Your presets have changed just now. Look at the name again.",
          "Renames \xe2\x80\x9c"
          "A long name that a pers\xe2\x80\xa6\xe2\x80\x9d in Everything from the sum\xe2\x80\xa6.",
          "The last save of this preset is not finished yet. The app tells you when it is. Then you can try again.",
          "An earlier change still uses this name. Try again in a moment, or choose another name."}) {
        const auto shown = juce::String::fromUTF8(text);
        CAPTURE(shown);
        CAPTURE(message->getWidth());
        message->setText(shown, juce::dontSendNotification);
        CHECK(isReadInFull(*message));
    }
}

TEST_CASE("a new name for a folder in between does not lead the name of a preset to another one")
{
    SavingPage rig;
    rig.pickOwn("Hard");
    rig.pressWord("Rename");
    rig.pressWord("Live");
    rig.pressWord("Rename folder");
    REQUIRE(rig.typed() == "Live");
    rig.typeName("Stage");
    rig.acceptLine();
    REQUIRE(rig.typed() == "Hard"); // The line for the preset is back.

    rig.choose("Tour");
    CHECK(rig.preset() == "Tour");
    CHECK(rig.typed() == "no line");
    CHECK(rig.shownKept() == "Soft 20, Hard 90, Stage/Tour 60");
}

TEST_CASE("the arrows step through the open folder")
{
    SavingPage rig;
    SUBCASE("of the preset in use, while the list is closed")
    {
        rig.pickOwn("Soft");
        rig.wayBack().onClick();
        rig.settle();
        REQUIRE_FALSE(rig.isListOpen());
        for (const juce::String name : {"Hard", "Soft", "Hard"}) {
            rig.press(arrowOn);
            CHECK(rig.preset() == name);
        }
    }
    SUBCASE("that the list shows")
    {
        rig.openList();
        rig.pressWord("Live");
        CHECK(rig.preset() == "On every beat");
        rig.press(arrowBack);
        CHECK(rig.preset() == "Tour");
        rig.press(arrowBack);
        CHECK(rig.preset() == "Tour");
    }
    SUBCASE("and are gray for one without presets")
    {
        REQUIRE(rig.kept().makeFolder("Empty"));
        rig.settle();
        rig.openList();
        rig.pressWord("Empty");
        for (const auto& title : {arrowBack, arrowOn})
            CHECK_FALSE(find(rig.page, title).isEnabled());
        rig.pressWord("Defaults");
        for (const auto& title : {arrowBack, arrowOn})
            CHECK(find(rig.page, title).isEnabled());
    }
}

TEST_CASE("Save as begins with the own folder that is open, and otherwise with My presets")
{
    SavingPage rig;
    juce::String expected = "My presets";
    SUBCASE("while the list is closed") {}
    SUBCASE("while the list shows Defaults")
    {
        rig.openList();
    }
    SUBCASE("while the list shows a folder of the person")
    {
        rig.openList();
        rig.pressWord("Live");
        expected = "Live";
    }
    rig.saveAs();
    CHECK(rig.typed() == "On every beat 1");
    for (const juce::String name : {"My presets", "Live"}) {
        CAPTURE(name);
        REQUIRE(rig.wordButton(name) != nullptr);
        CHECK(rig.wordButton(name)->getToggleState() == (name == expected));
    }
    CHECK_FALSE(rig.wordButton("Defaults")->isEnabled());
}

TEST_CASE("another name for an own preset changes no song, and the row has it at once")
{
    SavingPage rig;
    rig.pickOwn("Hard");
    const auto song = rig.app.editor.song();
    rig.pressWord("Rename");
    CHECK(rig.typed() == "Hard");
    SUBCASE("one that is free")
    {
        rig.typeName("Harder");
        rig.acceptLine();
        CHECK(rig.app.editor.song() == song);
        CHECK(rig.shownKept() == "Soft 20, Harder 90, Live/Tour 60");
        CHECK(rig.preset() == "Harder");
        CHECK(rig.lit() == "Harder");
        rig.moveDepth();
        rig.save(); // It is still the one that was picked.
        CHECK(rig.typed() == "no line");
        CHECK(rig.shownKept() == "Soft 20, Harder " + juce::String{rig.depth()} + ", Live/Tour 60");
    }
    SUBCASE("one that another preset has")
    {
        rig.typeName("Soft");
        rig.acceptLine();
        CHECK(rig.typed() == "Soft");
        CHECK(rig.shownKept() == asIs);
        CHECK(rig.app.editor.song() == song);
    }
}

TEST_CASE("Delete takes an own preset out of the list after a question, and the effect keeps its settings")
{
    SavingPage rig;
    rig.pickOwn("Hard");
    const auto song = rig.app.editor.song();
    rig.pressWord("Delete");
    CHECK(rig.shownKept() == asIs);
    letTimeGoBy(1100);
    rig.pressWord("Really delete?");
    CHECK(rig.shownKept() == "Soft 20, Live/Tour 60");
    CHECK(rig.app.editor.song() == song);
    CHECK(rig.depth() == 90);
    CHECK(rig.preset() == "No preset");
}

TEST_CASE("the question of Delete is not about a preset with the same name and number for another effect")
{
    SavingPage rig;
    const Delay delay{.repeats = Repeats{83}};
    rig.putEffect(4, delay);
    REQUIRE(rig.kept(delay).save({{"Soft", delay}}));
    REQUIRE(rig.numberOf("Soft", delay) == rig.numberOf("Soft"));
    rig.press(next); // The Delay has come into view.
    REQUIRE(rig.shown() == "FX 5 Pumper");
    rig.pickOwn("Soft");
    rig.pressWord("Delete");
    REQUIRE(rig.wordButton("Really delete?") != nullptr);

    rig.press(previous);
    REQUIRE(rig.shown() == "FX 4 Delay");
    REQUIRE(rig.preset() == "Soft");
    CHECK(rig.wordButton("Really delete?") == nullptr);
    rig.pressWord("Delete");
    CHECK(rig.kept(delay).all().size() == 1);
    letTimeGoBy(1100);
    rig.pressWord("Really delete?");
    CHECK(rig.kept(delay).all().empty());
    CHECK(rig.shownKept() == asIs);
}

TEST_CASE("folders for presets can be made, renamed and deleted in the list")
{
    SavingPage rig;
    rig.openList();
    SUBCASE("a new one is open at once")
    {
        rig.pressWord("New folder");
        rig.typeName("Bass");
        rig.acceptLine();
        REQUIRE(rig.wordButton("Bass") != nullptr);
        CHECK(rig.wordButton("Bass")->getToggleState());
        CHECK(rig.inList().empty());
    }
    SUBCASE("a new one for a preset that is being saved")
    {
        rig.saveAs();
        rig.typeName("Mine");
        rig.pressWord("New folder");
        rig.typeName("Bass");
        rig.acceptLine();
        CHECK(rig.typed() == "Mine");
        rig.acceptLine();
        CHECK(rig.shownKept() == asIs + ", Bass/Mine 70");
    }
    SUBCASE("another name")
    {
        rig.pressWord("Live");
        rig.pressWord("Rename folder");
        rig.typeName("Stage");
        rig.acceptLine();
        CHECK(rig.shownKept() == "Soft 20, Hard 90, Stage/Tour 60");
        CHECK(rig.wordButton("Stage")->getToggleState());
    }
    SUBCASE("with all presets in it")
    {
        rig.pressWord("Live");
        rig.pressWord("Delete folder");
        letTimeGoBy(1100);
        rig.pressWord("Really delete?");
        CHECK(rig.shownKept() == "Soft 20, Hard 90");
        CHECK(rig.wordButton("Live") == nullptr);
    }
}

TEST_CASE("each kind of effect has its own presets and folders")
{
    SavingPage rig;
    rig.press(previous);
    REQUIRE(rig.shown() == "FX 4 EQ");
    rig.openList();
    CHECK(rig.wordButton("Live") == nullptr);
    rig.pressWord("My presets");
    CHECK(rig.inList().empty());
}

TEST_CASE("another kind of effect in the same place does not get the name of a preset of the one before")
{
    SavingPage rig;
    for (const auto* name : {"Far", "Near"}) // As many as for the Pumper, so that they have the same numbers.
        REQUIRE(rig.kept(Delay{}).save({{name, Delay{.repeats = Repeats{80}}}}));
    rig.pickOwn("Hard");
    rig.putEffect(5, Delay{.repeats = Repeats{33}});
    CHECK(rig.preset() == "No preset");
}

TEST_CASE("an armed note cannot be kept as a preset, so Save as says why")
{
    SavingPage rig;
    rig.workspace.showSide(PatternSide::automation);
    rig.workspace.putAutomationNote({5, 0});
    rig.workspace.setArmed(true);
    REQUIRE(rig.workspace.isArmed());
    rig.settle();
    rig.saveAs();
    rig.acceptLine();
    CHECK(rig.typed() == "On every beat 1");
    CHECK(rig.shownKept() == asIs);
}
