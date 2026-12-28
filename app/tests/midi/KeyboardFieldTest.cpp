#include "../files/ExportRig.h"
#include "../files/QuickPage.h"
#include "PretendKeyboards.h"
#include "shell/Picture.h"
#include "sound/MidiSettings.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

const juce::String fieldName = "MIDI keyboard: ";

using PlugIn = std::function<void(PretendKeyboards&)>;

PlugIn connected(const juce::StringArray& names)
{
    return [names](PretendKeyboards& keyboards) {
        for (const auto& name : names)
            keyboards.plugIn(name);
    };
}

/// The field, by what a screen reader calls it.
juce::Component* fieldIn(const juce::Component& parent)
{
    for (auto* child : parent.getChildren()) {
        if (child->getTitle().startsWith(fieldName))
            return child;
        if (auto* found = fieldIn(*child))
            return found;
    }
    return nullptr;
}

/// The section about MIDI, as large as on the page. The keyboards exist only in here.
struct Settings {
    explicit Settings(const PlugIn& plugIn = {}, bool opensNow = true)
    {
        if (plugIn)
            plugIn(pretend);
        if (opensNow)
            midi.open(pretend.inputs());
        panel.setSize(1248, 169);
    }

    juce::Component& field()
    {
        auto* found = fieldIn(panel);
        REQUIRE_MESSAGE(found != nullptr, "the settings have no field that names the MIDI keyboards");
        return *found;
    }
    juce::String text() { return field().getTitle().fromFirstOccurrenceOf(fieldName, false, false); }
    juce::String tooltip()
    {
        auto* client = dynamic_cast<juce::TooltipClient*>(&field());
        REQUIRE(client != nullptr);
        return client->getTooltip();
    }
    juce::Image picture() { return field().createComponentSnapshot(field().getLocalBounds()); }

    PretendKeyboards pretend;
    MidiKeyboards midi;
    MidiSettings panel{midi};
};

juce::Image pictureOf(const PlugIn& plugIn)
{
    return Settings{plugIn}.picture();
}

bool isSame(const juce::Image& one, const juce::Image& other)
{
    REQUIRE(one.getBounds() == other.getBounds());
    for (int y = 0; y < one.getHeight(); ++y)
        for (int x = 0; x < one.getWidth(); ++x)
            if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                return false;
    return true;
}

/// What the field paints beyond its edges, where the page would cut it. The soft edge of a letter does not count.
bool goesBeyondItsEdges(Settings& rig)
{
    constexpr int around = 60;
    const auto field = rig.field().getLocalBounds();
    rig.field().setPaintingIsUnclipped(true);
    auto picture = rig.field().createComponentSnapshot(field.expanded(around), false);
    picture.clear(field.expanded(1) + juce::Point{around, around});
    return !isSame(picture, juce::Image{picture.getFormat(), picture.getWidth(), picture.getHeight(), true});
}
bool goesBeyondItsEdges(const PlugIn& plugIn)
{
    Settings rig{plugIn};
    return goesBeyondItsEdges(rig);
}

/// 200 letters. Two of them differ only by the digit, which is in the middle.
juce::String longName(int digit)
{
    return "Keyboard " + juce::String::repeatedString("very long ", 9) + juce::String(digit) +
           juce::String::repeatedString(" very long", 10);
}

/// As long as Windows lets a name be.
const juce::StringArray fourNames{"Keystation 88 MK3 USB MIDI In 1", "Launchkey MK3 49 LKMK3 MIDI Out",
                                  "MIDIIN2 (Launchkey MK3 49 MIDI)", "MIDIIN3 (Komplete Kontrol A25 )"};

/// Every state at once, each with names that hardly fit.
void plugInAll(PretendKeyboards& keyboards)
{
    keyboards.plugIn(longName(1));
    keyboards.plugIn(longName(2));
    keyboards.plugInWhileInUse(longName(3));
    keyboards.plugIn(longName(4));
}

struct PageWithSettings : QuickPage {
    explicit PageWithSettings(const PlugIn& plugIn, juce::Point<int> size = {1280, 800})
    {
        plugIn(pretend);
        model.openMidi(pretend.inputs());
        page.setSize(size.x, size.y);
        for (const auto* text : {"Options", "Settings", "MIDI"}) {
            button(text).onClick();
            settle();
        }
    }

    PretendKeyboards pretend;
};

} // namespace

TEST_CASE("the settings name the MIDI keyboards, and a screen reader and the tooltip have the whole text")
{
    SUBCASE("none")
    {
        Settings rig;
        CHECK(rig.text() == "None connected");
        CHECK(rig.tooltip() == "None connected");
    }
    SUBCASE("one")
    {
        Settings rig{connected({"ELZ_1 play"})};
        CHECK(rig.text() == "ELZ_1 play");
        CHECK(rig.tooltip() == "ELZ_1 play");
    }
    SUBCASE("several")
    {
        Settings rig{connected(fourNames)};
        CHECK(rig.text() == fourNames.joinIntoString(", "));
        CHECK(rig.tooltip() == fourNames.joinIntoString(", "));
    }
    SUBCASE("a very long name")
    {
        Settings rig{connected({longName(1)})};
        CHECK(rig.text() == longName(1));
        CHECK(rig.tooltip() == longName(1));
    }
}

TEST_CASE("the settings name a MIDI keyboard that RibBit cannot use, and says why that may be")
{
    SUBCASE("the only one")
    {
        Settings rig{[](auto& keyboards) { keyboards.plugInWhileInUse("ELZ_1 play"); }};
        CHECK(rig.text() == "RibBit cannot use ELZ_1 play. Another program may be using it. "
                            "RibBit tries again when it comes to the front.");
    }
    SUBCASE("both")
    {
        Settings rig{[](auto& keyboards) {
            keyboards.plugInWhileInUse("ELZ_1 play");
            keyboards.plugInWhileInUse("Keystation");
        }};
        CHECK(rig.text() == "RibBit cannot use ELZ_1 play, Keystation. Another program may be using them. "
                            "RibBit tries again when it comes to the front.");
    }
    SUBCASE("one of two")
    {
        Settings rig{[](auto& keyboards) {
            keyboards.plugInWhileInUse("ELZ_1 play");
            keyboards.plugIn("Keystation");
        }};
        CHECK(rig.text() == "Keystation. RibBit cannot use ELZ_1 play. Another program may be using it. "
                            "RibBit tries again when it comes to the front.");
    }
}

TEST_CASE("the settings say at once that a MIDI keyboard is unplugged, and which one, until it is back")
{
    Settings rig{[](auto& keyboards) {
        keyboards.plugIn("ELZ_1 play");
        keyboards.plugInWhileInUse("Keystation");
        keyboards.plugIn("Launchkey");
    }};
    rig.pretend.unplug("ELZ_1 play");
    CHECK(rig.text() == "Launchkey. RibBit cannot use Keystation. Another program may be using it. "
                        "No longer connected: ELZ_1 play. RibBit tries again when it comes to the front.");
    CHECK(rig.tooltip() == "Launchkey\nRibBit cannot use Keystation. Another program may be using it. "
                           "No longer connected: ELZ_1 play. RibBit tries again when it comes to the front.");
    rig.pretend.unplug("Keystation");
    CHECK(rig.text() == "Launchkey. No longer connected: ELZ_1 play, Keystation.");
    rig.pretend.unplug("Launchkey");
    CHECK(rig.text() == "None connected. No longer connected: ELZ_1 play, Keystation, Launchkey.");
    rig.pretend.plugIn("Keystation");
    CHECK(rig.text() == "Keystation. No longer connected: ELZ_1 play, Launchkey.");
    rig.pretend.plugIn("ELZ_1 play");
    rig.pretend.plugIn("Launchkey");
    CHECK(rig.text() == "Keystation, ELZ_1 play, Launchkey");
    rig.pretend.unplugAndPlugIn("Keystation");
    CHECK(rig.text() == "ELZ_1 play, Launchkey, Keystation");
}

TEST_CASE("the settings follow when the MIDI keyboards are opened after them, and name one that is plugged in later")
{
    Settings rig{connected({"ELZ_1 play"}), false};
    CHECK(rig.text() == "None connected");
    rig.midi.open(rig.pretend.inputs());
    CHECK(rig.text() == "ELZ_1 play");
    rig.pretend.plugIn("Keystation");
    CHECK(rig.text() == "ELZ_1 play, Keystation");
    CHECK(rig.tooltip() == "ELZ_1 play, Keystation");
}

TEST_CASE("the names of the MIDI keyboards push nothing away and lie on nothing")
{
    Settings none, rig{plugInAll};
    rig.pretend.unplug(longName(4));
    for (int index = 0; index < rig.panel.getNumChildComponents(); ++index) {
        const auto& part = *rig.panel.getChildComponent(index);
        CAPTURE(part.getTitle());
        CHECK(part.getBounds() == none.panel.getChildComponent(index)->getBounds());
        CHECK(rig.panel.getLocalBounds().contains(part.getBounds()));
        for (const auto* other : rig.panel.getChildren())
            if (other != &part)
                CHECK_FALSE(part.getBounds().intersects(other->getBounds()));
    }
}

TEST_CASE("nothing in the field for MIDI keyboards goes on beyond its edges")
{
    juce::StringArray many;
    for (int number = 10; number < 90; ++number)
        many.add("Studio rack with many ports " + juce::String(number));
    CHECK_FALSE(goesBeyondItsEdges(PlugIn{}));
    CHECK_FALSE(goesBeyondItsEdges(connected({longName(1)})));
    CHECK_FALSE(goesBeyondItsEdges(connected({juce::String::repeatedString("W", 200)})));
    CHECK_FALSE(goesBeyondItsEdges(connected(fourNames)));
    CHECK_FALSE(goesBeyondItsEdges(connected(many)));

    Settings rig{plugInAll};
    rig.pretend.unplug(longName(4));
    CHECK_FALSE(goesBeyondItsEdges(rig));
}

TEST_CASE("four MIDI keyboards with names as long as Windows allows are there with every letter")
{
    const auto usual = pictureOf(connected(fourNames));
    for (int name = 0; name < fourNames.size(); ++name)
        for (const int letter : {9, 15, 20, 30}) {
            auto others = fourNames;
            others.set(name, fourNames[name].replaceSection(letter, 1, "#"));
            CAPTURE(others[name]);
            CHECK_FALSE(isSame(usual, pictureOf(connected(others))));
        }
}

TEST_CASE("a MIDI keyboard with a very long name shows how the name begins and ends, also when it is one long word")
{
    for (const auto& name : {juce::String::repeatedString("W", 200), longName(1)}) {
        CAPTURE(name);
        const auto usual = pictureOf(connected({name}));
        CHECK_FALSE(isSame(usual, pictureOf(connected({"M" + name.substring(1)}))));
        CHECK_FALSE(isSame(usual, pictureOf(connected({name.dropLastCharacters(1) + "M"}))));
    }
}

TEST_CASE("MIDI keyboards whose very long names differ in one letter can still be told apart")
{
    const auto usual = pictureOf(connected({longName(1), longName(2), longName(3), longName(4)}));
    CHECK_FALSE(isSame(usual, pictureOf(connected({longName(0), longName(2), longName(3), longName(4)}))));
    CHECK_FALSE(isSame(usual, pictureOf(connected({longName(1), longName(2), longName(3), longName(5)}))));
}

TEST_CASE("more MIDI keyboards than there is room for are counted, and the tooltip names them")
{
    juce::StringArray many;
    for (int number = 100; number < 160; ++number)
        many.add("Port " + juce::String(number) + " of a very large rack");
    const auto fewer = juce::StringArray{many.strings.data(), many.size() - 1};
    CHECK_FALSE(isSame(pictureOf(connected(many)), pictureOf(connected(fewer))));
    Settings rig{connected(many)};
    CHECK(rig.tooltip() == many.joinIntoString(", "));
}

TEST_CASE("on the page, the field for MIDI keyboards is in reach of the pointer and follows what is plugged in and out")
{
    atEachPageSize([](juce::Point<int> size) {
        PageWithSettings rig{connected({"ELZ_1 play"}), size};
        auto* field = fieldIn(rig.page);
        REQUIRE_MESSAGE(field != nullptr, "the settings have no field that names the MIDI keyboards");
        CHECK(rig.page.getComponentAt(rig.placeOf(*field)) == field);
        CHECK(rig.page.getLocalBounds().contains(rig.page.getLocalArea(field, field->getLocalBounds())));
        CHECK(field->getTitle() == "MIDI keyboard: ELZ_1 play");
        rig.pretend.unplug("ELZ_1 play");
        CHECK(field->getTitle() == "MIDI keyboard: None connected. No longer connected: ELZ_1 play.");
        rig.pretend.plugIn("ELZ_1 play");
        CHECK(field->getTitle() == "MIDI keyboard: ELZ_1 play");
    });
}

//   ICONSEQUENCE_PICTURES=/tmp/pictures app_midi_tests -tc="pictures of the field*"
TEST_CASE("pictures of the field for MIDI keyboards")
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    look::AppLookAndFeel style;
    juce::LookAndFeel::setDefaultLookAndFeel(&style);
    const std::vector<std::pair<juce::String, PlugIn>> states{
        {"none", connected({})},
        {"one", connected({"ELZ_1 play"})},
        {"two", connected({"ELZ_1 play", "Launchkey MK3 49"})},
        {"four", connected(fourNames)},
        {"in-use", [](auto& keyboards) { keyboards.plugInWhileInUse("ELZ_1 play"); }},
        {"one-left", connected({"ELZ_1 play", "Launchkey MK3 49"})},
        {"unplugged", connected({"ELZ_1 play"})},
        {"long", connected({longName(1)})},
        {"all-at-once", plugInAll},
    };
    for (const auto& [name, plugIn] : states)
        for (const auto size : {juce::Point{1280, 800}, juce::Point{960, 600}}) {
            PageWithSettings rig{plugIn, size};
            if (name == "unplugged" || name == "one-left")
                rig.pretend.unplug("ELZ_1 play");
            if (name == "all-at-once")
                rig.pretend.unplug(longName(4));
            const auto file = name + "-" + juce::String(size.x) + ".png";
            CHECK(savePicture(rig.page, juce::File{folder}.getChildFile(file)).wasOk());
        }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}
