#include "../ButtonLook.h"
#include "../ListsInside.h"
#include "SynthRig.h"
#include "synth/SynthArea.h"
#include "synth/ToText.h"

using namespace iconsequence;
using test::ListsInside;
using test::SynthRig;

namespace {
const juce::String setNotes = "Set notes";
constexpr SlotRect block{.track = 0, .step = 0, .tracks = 3, .steps = 4};
constexpr SlotPosition aNote{0, 0}, anotherNote{0, 1}, aStop{1, 0}, noteWithoutInstrument{1, 2}, aBreak{2, 3};
constexpr SlotPosition anEmptySlot{2, 0}, noteBesideTheBlock{0, 5};

enum class Place { strip, page };

// A song with three instruments, and the row of buttons in one of its places. The block that is selected holds
// every kind of slot, and a note whose instrument is not in the song.
struct SetNotesRig : SynthRig {
    explicit SetNotesRig(Place place)
    {
        auto song = makeNewSong();
        song.instruments.clear();
        for (const auto& preset : test::smallPresets())
            song.instruments.push_back(preset.sound);
        // In a new song, the first column plays the first pattern in the first row, and so on.
        const auto put = [&](SlotPosition place, const Slot& slot) {
            song.patterns.at(static_cast<size_t>(rowOf(place.track))).at(inPattern(place)) = slot;
        };
        put(aNote, Note{.pitch = Pitch{60}, .velocity = Velocity{100}});
        put(anotherNote,
            Note{.pitch = Pitch{64}, .instrument = InstrumentNumber{2}, .velocity = Velocity{40}, .glide = true});
        put(aStop, Stop{});
        put(noteWithoutInstrument, Note{.pitch = Pitch{67}, .instrument = InstrumentNumber{9}});
        put(aBreak, PatternBreak{});
        put(noteBesideTheBlock, Note{.pitch = Pitch{72}});
        const auto empty = patternWithNumber(rowCount);
        song.patterns.push_back({.id = empty});
        song.order.push_back(Column::with(empty));
        REQUIRE(workspace.openSong(song).ok());

        if (place == Place::page) {
            openPage();
        } else {
            const auto bounds = layout::areaBounds().synth;
            strip = std::make_unique<SynthArea>(app);
            strip->setSize(bounds.getWidth(), bounds.getHeight());
        }
        workspace.select(block);
        settle();
    }

    juce::Component& row() { return strip != nullptr ? static_cast<juce::Component&>(*strip) : page->titleRow(); }

    void choose(int instrumentNumber)
    {
        while (workspace.instrument().value() < instrumentNumber) {
            test::press(row(), "Next instrument");
            settle();
        }
    }

    // What the grid shows when these slots get this instrument.
    SlotGrid slotsWith(int instrumentNumber, const std::vector<SlotPosition>& notes) const
    {
        auto slots = workspace.shownSlots();
        for (const auto place : notes)
            std::get<Note>(slots.at(place)).instrument = InstrumentNumber{instrumentNumber};
        return slots;
    }

    Workspace& workspace = app.workspace;
    Editor& editor = app.editor;
    std::unique_ptr<SynthArea> strip;
};

// The row stands in the strip under the grid and in the title of the synth page.
void inBothPlaces(const std::function<void(SetNotesRig&, juce::Component&)>& check)
{
    for (const auto place : {Place::strip, Place::page}) {
        INFO((place == Place::strip ? "in the strip" : "on the page"));
        SetNotesRig rig{place};
        check(rig, rig.row());
    }
}

juce::String readOut(juce::Component& component)
{
    const auto reader = component.createAccessibilityHandler();
    return reader->getTitle() + ". " + reader->getHelp();
}

// A text that is too long for its label ends with dots instead of its last words.
bool isReadInFull(const juce::Label& label)
{
    const auto room = label.getBorderSize().subtractedFrom(label.getLocalBounds()).toFloat();
    const auto lines = static_cast<int>(room.getHeight() / label.getFont().getHeight());
    juce::GlyphArrangement drawn;
    drawn.addFittedText(label.getFont(), label.getText(), room.getX(), room.getY(), room.getWidth(), room.getHeight(),
                        label.getJustificationType(), lines, label.getMinimumHorizontalScale());
    juce::String end;
    for (int glyph = drawn.getNumGlyphs() - 4; glyph < drawn.getNumGlyphs(); ++glyph)
        end += drawn.getGlyph(glyph).getCharacter();
    return label.getText().endsWith(end);
}
} // namespace

TEST_CASE("Set notes gives every selected note the current instrument in one step and changes nothing else")
{
    inBothPlaces([](SetNotesRig& rig, juce::Component& row) {
        rig.choose(3);
        const auto before = rig.workspace.shownSlots();
        const auto wanted = rig.slotsWith(3, {aNote, anotherNote, noteWithoutInstrument});
        test::press(row, setNotes);
        CHECK(rig.workspace.shownSlots() == wanted);
        CHECK(rig.workspace.selection() == block);
        CHECK(test::undoStepsIn(rig.editor) == 1);
        rig.editor.undo();
        CHECK(rig.workspace.shownSlots() == before);
    });
}

TEST_CASE("the notes stay selected and unchanged while another instrument is chosen for them")
{
    inBothPlaces([](SetNotesRig& rig, juce::Component& row) {
        const auto before = rig.editor.snapshot();
        SUBCASE("with the arrows")
        {
            rig.choose(3);
        }
        SUBCASE("from the list")
        {
            juce::Component window;
            window.setSize(1000, 700);
            ListsInside lists{window};
            test::press(row, "Instrument 1, Plain");
            lists.choose("3   Thud");
        }
        rig.settle();
        REQUIRE(rig.workspace.instrument() == InstrumentNumber{3});
        CHECK(rig.workspace.selection() == block);
        CHECK(rig.editor.snapshot() == before);

        const auto wanted = rig.slotsWith(3, {aNote, anotherNote, noteWithoutInstrument});
        test::press(row, setNotes);
        CHECK(rig.workspace.shownSlots() == wanted);
    });
}

TEST_CASE("a tap on a note shows the number, the name and the colour of its instrument")
{
    inBothPlaces([](SetNotesRig& rig, juce::Component& row) {
        const auto colour = look::instrumentColour(2);
        rig.choose(3);
        CHECK(test::pointsIn(test::buttonNamed(row, "Instrument 3, Thud"), colour) == 0);
        rig.workspace.select(SlotRect::single(anEmptySlot)); // A tap on one of several selected notes does not switch.
        rig.workspace.tapSlot(anotherNote);
        auto& badge = test::buttonNamed(row, "Instrument 2, Low");
        CHECK(test::pointsIn(badge, colour) > badge.getWidth() * badge.getHeight() / 2);
        if (rig.page != nullptr)
            CHECK(rig.shownSoundName() == "Low");
        rig.workspace.tapSlot(aNote);
        test::buttonNamed(row, "Instrument 1, Plain");
    });
}

TEST_CASE("while the list of sounds is open, a tap on a note leaves the instrument, and the next sound is for that one")
{
    SetNotesRig rig{Place::page};
    rig.workspace.select(SlotRect::single(anEmptySlot));
    InstrumentNumber listed{1};
    SUBCASE("which has a sound already")
    {
        rig.page->show(SynthPage::Shows::sounds);
    }
    SUBCASE("which is new")
    {
        listed = InstrumentNumber{4};
        rig.choose(4);
    }
    const auto low = rig.editor.song().instruments.at(1);
    rig.workspace.tapSlot(anotherNote);
    rig.settle();
    CHECK(rig.workspace.cursor() == anotherNote);
    CHECK(rig.workspace.instrument() == listed);

    test::press(*rig.page, "Thud");
    rig.settle();
    CHECK(rig.editor.song().instruments.at(1) == low);
    REQUIRE(rig.editor.song().findInstrument(listed) != nullptr);
    CHECK(rig.editor.song().findInstrument(listed)->name == "Thud");
    rig.workspace.tapSlot(anotherNote);
    CHECK(rig.workspace.instrument() == listed); // The list stays open to try others.

    test::press(*rig.page, "Edit");
    rig.workspace.tapSlot(anotherNote);
    CHECK(rig.workspace.instrument() == InstrumentNumber{2});
}

TEST_CASE("while a name is typed for a sound, a tap on a note leaves the instrument and the name")
{
    SetNotesRig rig{Place::page};
    rig.workspace.select(SlotRect::single(anEmptySlot));
    auto& row = rig.row();
    SUBCASE("to save it")
    {
        rig.pressSaveAs();
    }
    SUBCASE("to rename it")
    {
        REQUIRE(rig.own.save({{.name = "Mine", .isDrum = false, .controls = {}}}).ok());
        rig.page->show(SynthPage::Shows::sounds);
        rig.pressInList("Mine");
        test::press(*rig.page, "Rename");
        test::press(*rig.page, "Edit"); // The line stays, and now only the line keeps the instrument.
    }
    auto& name = test::find<juce::TextEditor>(row, "Name of the sound");
    name.setText("Half a na");
    rig.settle();
    rig.workspace.tapSlot(anotherNote);
    rig.settle();
    CHECK(rig.workspace.cursor() == anotherNote);
    CHECK(rig.workspace.instrument() == InstrumentNumber{1});
    REQUIRE(name.getParentComponent()->isVisible());
    CHECK(name.getText() == "Half a na");

    test::press(row, "Cancel");
    rig.workspace.tapSlot(anotherNote);
    CHECK(rig.workspace.instrument() == InstrumentNumber{2});
}

TEST_CASE("Set notes gives a tapped note the instrument that is chosen after the tap")
{
    inBothPlaces([](SetNotesRig& rig, juce::Component& row) {
        rig.workspace.tapSlot(anotherNote);
        rig.settle();
        const auto before = rig.workspace.shownSlots();
        rig.choose(3);
        test::press(row, setNotes);
        CHECK(rig.workspace.shownSlots() == rig.slotsWith(3, {anotherNote}));
        CHECK(test::undoStepsIn(rig.editor) == 1);
        rig.workspace.undo();
        rig.settle();
        CHECK(rig.workspace.shownSlots() == before);
        CHECK(rig.workspace.instrument() == InstrumentNumber{3});
    });
}

TEST_CASE("Set notes in the empty slot changes nothing and says why")
{
    inBothPlaces([](SetNotesRig& rig, juce::Component& row) {
        rig.choose(4);
        REQUIRE(rig.editor.song().findInstrument(rig.workspace.instrument()) == nullptr);
        const auto before = rig.editor.snapshot();
        const test::Ear ear{rig.workspace};
        test::press(row, setNotes);
        CHECK(rig.editor.snapshot() == before);
        CHECK_FALSE(rig.editor.canUndo());
        CHECK(ear.message == "Choose a sound first.");
    });
}

TEST_CASE("Set notes is no step for Undo when the notes have the instrument already")
{
    inBothPlaces([](SetNotesRig& rig, juce::Component& row) {
        rig.choose(2);
        rig.workspace.tapSlot(anotherNote);
        const auto before = rig.editor.snapshot();
        const test::Ear ear{rig.workspace};
        test::press(row, setNotes);
        CHECK(rig.editor.snapshot() == before);
        CHECK_FALSE(rig.editor.canUndo());
        CHECK(ear.message.isEmpty());
    });
}

TEST_CASE("Set notes is grey while Clone or Select waits, and changes nothing")
{
    for (const auto press : {&Workspace::pressClone, &Workspace::pressSelect}) {
        inBothPlaces([&](SetNotesRig& rig, juce::Component& row) {
            auto& button = test::buttonNamed(row, setNotes);
            const auto before = rig.editor.snapshot();
            CHECK(button.isEnabled());
            (rig.workspace.*press)();
            REQUIRE(rig.workspace.isHalfDone());
            CHECK_FALSE(button.isEnabled());
            rig.workspace.setInstrument(InstrumentNumber{2});
            rig.settle();
            CHECK_FALSE(button.isEnabled());
            button.onClick();
            CHECK(rig.editor.snapshot() == before);
            rig.workspace.cancelHalfDone();
            CHECK(button.isEnabled());
        });
    }
}

TEST_CASE("Set notes is grey while no note is selected")
{
    inBothPlaces([](SetNotesRig& rig, juce::Component& row) {
        const auto& button = test::buttonNamed(row, setNotes);
        CHECK(button.isEnabled());
        for (const auto place : {aStop, aBreak, anEmptySlot}) {
            rig.workspace.tapSlot(place);
            CHECK_FALSE(button.isEnabled());
            rig.workspace.tapSlot(noteWithoutInstrument);
            CHECK(button.isEnabled());
        }
        rig.workspace.clear();
        rig.settle();
        CHECK_FALSE(button.isEnabled());
        rig.workspace.undo();
        rig.settle();
        CHECK(button.isEnabled());
        rig.workspace.showPlace(1);
        CHECK_FALSE(button.isEnabled());
        rig.workspace.showPlace(0);
        CHECK(button.isEnabled());
    });
}

TEST_CASE("a screen reader says what Set notes does and why it is grey")
{
    inBothPlaces([](SetNotesRig& rig, juce::Component& row) {
        auto& button = test::buttonNamed(row, setNotes);
        CHECK(readOut(button) == "Set notes. Gives the selected notes this instrument");
        rig.workspace.tapSlot(anEmptySlot);
        CHECK(readOut(button) == "Set notes. Select a note first, to give it this instrument");
    });
}

TEST_CASE("Set notes makes no sound of its own")
{
    inBothPlaces([](SetNotesRig& rig, juce::Component& row) {
        rig.choose(2);
        test::press(row, setNotes);
        rig.settle();
        CHECK(rig.run(48000) == 0.0f);
    });
}

TEST_CASE("Set notes does nothing while a finger holds the grid, and leaves the arrow keys to the grid")
{
    inBothPlaces([](SetNotesRig& rig, juce::Component& row) {
        rig.choose(2);
        const auto before = rig.editor.snapshot();
        rig.workspace.setDragging(true);
        test::press(row, setNotes);
        CHECK(rig.editor.snapshot() == before);
        rig.workspace.setDragging(false);
        test::press(row, setNotes);
        CHECK_FALSE(rig.editor.snapshot() == before);
        CHECK_FALSE(test::buttonNamed(row, setNotes).getMouseClickGrabsKeyboardFocus());
    });
}

TEST_CASE("Set notes stands between the right arrow and Copy, and everything in the row has room")
{
    inBothPlaces([](SetNotesRig& rig, juce::Component& row) {
        auto sound = test::smallPresets()[0].sound;
        sound.name = std::string(longestInstrumentName, 'W');
        REQUIRE(rig.workspace.change(replaceInstrument(InstrumentNumber{1}, sound)));
        rig.settle();

        auto& button = test::buttonNamed(row, setNotes);
        const auto& picker = *button.getParentComponent();
        const auto next = test::buttonNamed(row, "Next instrument").getBounds();
        const auto copy = test::buttonNamed(row, "Copy").getBounds();
        CHECK(next.getRight() < button.getX());
        CHECK(button.getRight() < copy.getX());
        for (const auto& part : {button.getBounds(), copy}) {
            CHECK(picker.getLocalBounds().contains(part));
            CHECK(part.getWidth() >= look::size::touchTarget);
            CHECK(part.getHeight() >= look::size::touchTarget);
        }
        constexpr int margins = 12;
        CHECK(juce::GlyphArrangement::getStringWidthInt(look::font::body(), setNotes) + margins <= button.getWidth());

        constexpr int roomForAName = 220;
        const auto name = "Sound: " + toText(sound.name);
        CHECK(test::buttonNamed(row, name).getWidth() >= roomForAName);
        for (const auto* one : row.getChildren())
            for (const auto* other : row.getChildren())
                if (one != other && one->isVisible() && other->isVisible())
                    CHECK_FALSE(one->getBounds().intersects(other->getBounds()));
    });
}

TEST_CASE("the longest name of a sound ends before the arrow at the end of its button")
{
    inBothPlaces([](SetNotesRig& rig, juce::Component& row) {
        const auto buttonWithTheName = [&](const std::string& name) {
            auto sound = test::smallPresets()[0].sound;
            sound.name = name;
            REQUIRE(rig.workspace.change(replaceInstrument(InstrumentNumber{1}, sound)));
            rig.settle();
            auto& button = test::buttonNamed(row, "Sound: " + toText(name));
            CHECK(button.getTooltip().startsWith(toText(name) + ". ")); // All of it, also when it is cut.
            return button.createComponentSnapshot(button.getLocalBounds(), true, 1.0f);
        };
        // How many columns of pixels at the right end look the same.
        const auto sameAtTheEnd = [](const juce::Image& one, const juce::Image& other) {
            for (int x = one.getWidth() - 1; x >= 0; --x)
                for (int y = 0; y < one.getHeight(); ++y)
                    if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                        return one.getWidth() - 1 - x;
            return one.getWidth();
        };

        const auto withoutLetters = buttonWithTheName(".");
        const auto arrow = withoutLetters.getHeight() / 2 + 6;
        for (const std::string name :
             {"WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", "Warm brass with a slow filter and echoes"}) {
            INFO(name);
            REQUIRE(static_cast<int>(name.size()) == longestInstrumentName);
            const auto same = sameAtTheEnd(buttonWithTheName(name), withoutLetters);
            CHECK(same >= arrow);
            CHECK(same < withoutLetters.getWidth() / 2);
        }
    });
}

TEST_CASE("everything that the line for a name says can be read beside Set notes")
{
    SetNotesRig rig{Place::page};
    auto& title = rig.row();
    rig.pressSaveAs();
    auto& name = test::find<juce::TextEditor>(title, "Name of the sound");
    auto& line = *name.getParentComponent();
    juce::Label* message = nullptr;
    for (auto* child : line.getChildren()) {
        CHECK(line.getLocalBounds().contains(child->getBounds()));
        if (auto* label = dynamic_cast<juce::Label*>(child))
            message = label;
    }
    REQUIRE(message != nullptr);
    for (const auto* text :
         {"For now, your own sounds are gone when the app closes. The song keeps the ones it uses.",
          "This folder already has a sound with this name. This replaces it.",
          "Renames \xe2\x80\x9c"
          "A long name that a pers\xe2\x80\xa6\xe2\x80\x9d in Everything from the sum\xe2\x80\xa6.",
          "Your sounds have changed just now. Look at the name again.",
          "You have more than one sound with this name. Choose another name.",
          "The last save of this sound is not finished yet. The app tells you when it is. Then you can try again.",
          "This name is still in use while an earlier change is being saved. Try again in a moment, or choose another "
          "name."}) {
        CAPTURE(text);
        CAPTURE(message->getWidth());
        message->setText(juce::String::fromUTF8(text), juce::dontSendNotification);
        CHECK(isReadInFull(*message));
    }
}
