#include "../Messages.h"
#include "Checks.h"
#include "TwoRowRig.h"

#include "keyboard/ChoiceButton.h"
#include "keyboard/ComputerKeys.h"
#include "keyboard/TwoRowLayout.h"

#include <array>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

const juce::StringArray noteNames{"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
const juce::StringArray scaleNames{"Off", "Major", "Minor", "7", "Maj7", "Min7", "Hungarian Minor"};
constexpr int majorScale = 1;

/// The two rows in the view that starts at B-0, with the two choices beside the overview.
struct ColouredRows : TwoRowRig {
    using TwoRowRig::TwoRowRig;

    ChoiceButton& choice(const juce::String& label)
    {
        for (auto* child : area.getChildren())
            if (auto* button = dynamic_cast<ChoiceButton*>(child); button && button->getButtonText() == label)
                return *button;
        FAIL("No choice is called ", label);
        std::abort();
    }
    void choose(int root, int scale)
    {
        choice("Root").onChoose(root);
        choice("Scale or chord").onChoose(scale);
    }
    juce::String chosen() { return choice("Root").getTitle() + "; " + choice("Scale or chord").getTitle(); }

    juce::Image picture() { return keys().createComponentSnapshot(keys().getLocalBounds()); }

    /// The names of the light keys in a row, each once, from C on.
    juce::String lightKeys(KeyRow row)
    {
        const auto image = picture();
        const bool isTop = row == KeyRow::top;
        juce::StringArray light;
        for (int note = 0; note < 12; ++note) {
            const int place = firstPlaceOf(note, row);
            const auto colour = colourOf(image, row, place);
            CHECK(colour == colourOf(image, row, place + 12 < (isTop ? 24 : 25) ? place + 12 : place));
            const auto wanted = isTop ? look::colour::topKeyLight : look::colour::bottomKeyLight;
            CHECK((colour == wanted || colour == look::colour::rowKeyDark));
            if (colour == wanted)
                light.add(noteNames[note]);
        }
        return light.joinIntoString(" ");
    }

    /// The colours of the keys that play none of these notes, each once, in both rows together.
    juce::Array<juce::Colour> coloursOfOthers(const juce::StringArray& notes)
    {
        const auto image = picture();
        juce::Array<juce::Colour> colours;
        for (int note = 0; note < 12; ++note)
            for (const auto row : {KeyRow::bottom, KeyRow::top})
                if (!notes.contains(noteNames[note]))
                    colours.addIfNotAlreadyThere(colourOf(image, row, firstPlaceOf(note, row)));
        return colours;
    }

private:
    /// E lies over the left edge of the first C, which is the second key.
    static int firstPlaceOf(int note, KeyRow row) { return row == KeyRow::top ? (note + 8) % 12 : note + 1; }

    /// Beside the middle of the key, where neither a name nor a circle lies.
    juce::Colour colourOf(const juce::Image& image, KeyRow row, int place)
    {
        const bool isTop = row == KeyRow::top;
        const auto middle = isTop ? onTopKey(place) : onBottomKey(place);
        const int y = isTop ? 5 : juce::roundToInt(static_cast<float>(image.getHeight()) * 0.56f) + 3;
        return image.getPixelAt(juce::roundToInt(middle.x) - 7, y);
    }
};

/// Shows a list inside a component instead of in a window on the screen.
class ListInside final : public juce::LookAndFeel_V4 {
public:
    ListInside()
    {
        place.setSize(1000, 700);
        setDefaultLookAndFeel(this);
    }
    ~ListInside() override { setDefaultLookAndFeel(nullptr); }

    juce::Component* getParentComponentForMenuOptions(const juce::PopupMenu::Options&) override { return &place; }

    juce::StringArray lines()
    {
        juce::StringArray names;
        forEachLine(place, [&](juce::AccessibilityHandler& line) { names.add(line.getTitle()); });
        return names;
    }
    void pressLine(int wanted)
    {
        int number = 0;
        std::function<void()> press;
        forEachLine(place, [&](juce::AccessibilityHandler& line) {
            if (number++ == wanted)
                press = [actions = line.getActions()] { actions.invoke(juce::AccessibilityActionType::press); };
        });
        REQUIRE(press);
        press();
        deliverMessages();
    }
    void choose(int wanted)
    {
        pressLine(wanted);
        REQUIRE(lines().isEmpty());
    }

private:
    static void forEachLine(juce::Component& parent, const std::function<void(juce::AccessibilityHandler&)>& use)
    {
        for (auto* child : parent.getChildren()) {
            const auto reader = child->createAccessibilityHandler();
            if (reader->getRole() == juce::AccessibilityRole::menuItem)
                use(*reader);
            forEachLine(*child, use);
        }
    }

    juce::Component place;
};

} // namespace

TEST_CASE("the original Keytar choices keep their intervals at all 12 roots in both rows")
{
    const std::array<std::vector<int>, 7> semitones{{{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11},
                                                     {0, 2, 4, 5, 7, 9, 11},
                                                     {0, 2, 3, 5, 7, 8, 10},
                                                     {0, 4, 7, 10},
                                                     {0, 4, 7, 11},
                                                     {0, 3, 7, 10},
                                                     {0, 2, 3, 6, 7, 8, 11}}};
    ColouredRows rig;
    for (int scale = 0; scale < scaleNames.size(); ++scale)
        for (int root = 0; root < noteNames.size(); ++root) {
            rig.choose(root, scale);
            CAPTURE(rig.chosen());
            juce::StringArray expected;
            for (int note = 0; note < 12; ++note)
                if (const auto& all = semitones[static_cast<std::size_t>(scale)];
                    std::ranges::find(all, (note - root + 12) % 12) != all.end())
                    expected.add(noteNames[note]);
            CHECK(rig.lightKeys(KeyRow::bottom) == expected.joinIntoString(" "));
            CHECK(rig.lightKeys(KeyRow::top) == expected.joinIntoString(" "));
        }
}

TEST_CASE("Hungarian Minor keeps both Keytar rows chromatic until Scale only is on")
{
    ColouredRows rig;
    const int scale = scaleNames.indexOf("Hungarian Minor");
    REQUIRE(scale < std::ssize(scaleTable()));
    for (const int width : {960, 1280}) {
        CAPTURE(width);
        rig.area.setTransform(juce::AffineTransform::scale(static_cast<float>(width) / 1280));
        for (const int root : {0, 2}) {
            rig.choose(root, scale);
            CAPTURE(rig.chosen());
            CHECK(rig.clickWrites(rig.onBottomKey(1)) == "C-1");
            CHECK(rig.clickWrites(rig.onTopKey(0)) == "E-1");

            click(rig.area, "Scale only");
            const float keyWidth = static_cast<float>(rig.keys().getWidth()) / 15;
            juce::StringArray bottom, top;
            for (int i = 0; i < 7; ++i) {
                const auto x = static_cast<float>(i + 1) * keyWidth;
                bottom.add(rig.clickWrites({x + keyWidth / 2, rig.onBottomKey(0).y}));
                top.add(rig.clickWrites({x, 10.0f}));
            }
            CHECK(bottom.joinIntoString(" ") ==
                  (root == 0 ? "C-1 D-1 D#1 F#1 G-1 G#1 B-1" : "C#1 D-1 E-1 F-1 G#1 A-1 A#1"));
            CHECK(top.joinIntoString(" ") ==
                  (root == 0 ? "F#1 G-1 G#1 B-1 C-2 D-2 D#2" : "E-1 F-1 G#1 A-1 A#1 C#2 D-2"));
            click(rig.area, "Scale only");
        }
    }
}

TEST_CASE("the dark keys of both rows are the same black, with any root and with a scale or a chord")
{
    struct Choice {
        int root, scale;
        const char* light;
    };
    ColouredRows rig;
    for (const auto& [root, scale, light] : {Choice{0, 1, "C D E F G A B"}, Choice{2, 2, "C D E F G A A#"},
                                             Choice{7, 3, "D F G B"}, Choice{10, 5, "C# F G# A#"}}) {
        rig.choose(root, scale);
        CAPTURE(rig.chosen());
        CHECK(rig.coloursOfOthers(juce::StringArray::fromTokens(light, false)) ==
              juce::Array<juce::Colour>{look::colour::rowKeyDark});
    }
}

TEST_CASE("an edge keeps two dark keys apart that lie beside each other in the bottom row")
{
    ColouredRows rig;
    rig.choose(7, 3); // G 7: D F G B
    const auto image = rig.picture();
    const int y = image.getHeight() * 3 / 4;
    const float clearlyEdge = (look::colour::rowKeyDark.getBrightness() + look::colour::rowKeyEdge.getBrightness()) / 2;
    for (const int place : {1, 4, 9, 10, 13, 16, 21, 22}) { // C, D#, G# and A, each with a dark key on its right
        CAPTURE(place);
        const int line = juce::roundToInt(static_cast<float>(place + 1) * rig.wideKey());
        float brightest = 0;
        for (int x = line - 2; x <= line + 1; ++x)
            brightest = std::max(brightest, image.getPixelAt(x, y).getBrightness());
        CHECK(brightest > clearlyEdge);
        for (const int x : {line - 6, line + 6})
            CHECK(image.getPixelAt(x, y) == look::colour::rowKeyDark);
    }
}

TEST_CASE("the two rows start with C Major, and a few well-known scales and chords look right")
{
    ColouredRows rig;
    CHECK(rig.chosen() == "Root, C; Scale or chord, Major");
    CHECK(rig.lightKeys(KeyRow::bottom) == "C D E F G A B");
    rig.choose(2, 2);
    CHECK(rig.chosen() == "Root, D; Scale or chord, Minor");
    CHECK(rig.lightKeys(KeyRow::bottom) == "C D E F G A A#");
    rig.choose(7, 3);
    CHECK(rig.chosen() == "Root, G; Scale or chord, 7");
    CHECK(rig.lightKeys(KeyRow::top) == "D F G B");
    rig.choose(7, 0);
    CHECK(rig.chosen() == "Root, G; Scale or chord, Off");
    CHECK(rig.lightKeys(KeyRow::top) == noteNames.joinIntoString(" "));
}

TEST_CASE("the two lists offer every root and every scale, and each line chooses what it says")
{
    ColouredRows rig;
    ListInside list;
    for (int root = noteNames.size() - 1; root >= 0; --root) {
        rig.choice("Root").onClick();
        REQUIRE(list.lines() == noteNames);
        list.choose(root);
        CHECK(rig.chosen() == "Root, " + noteNames[root] + "; Scale or chord, Major");
    }
    for (const auto& info : scaleTable()) {
        CAPTURE(juce::String(info.label));
        rig.choice("Scale or chord").onClick();
        if (juce::String(info.group).isNotEmpty())
            list.pressLine(list.lines().indexOf(info.group));
        list.choose(list.lines().indexOf(info.label));
        CHECK(rig.chosen() == juce::String("Root, C; Scale or chord, ") + info.label);
        CHECK(rig.app.toggles.rootAndScale().scale == info.scale);
    }
}

TEST_CASE("only the name of the root is bold, in both rows")
{
    ColouredRows rig;
    constexpr int off = 0; // All keys are light, so only the names can differ.
    rig.choose(0, off);
    const auto withC = rig.picture();
    rig.choose(7, off);
    const auto withG = rig.picture();
    const auto hasChanged = [&](juce::Rectangle<int> part) {
        for (int y = part.getY(); y < part.getBottom(); ++y)
            for (int x = part.getX(); x < part.getRight(); ++x)
                if (withC.getPixelAt(x, y) != withG.getPixelAt(x, y))
                    return true;
        return false;
    };
    const int middle = withC.getHeight() * 56 / 100;
    juce::StringArray changed;
    for (int place = 0; place < 25; ++place)
        if (hasChanged(
                {juce::roundToInt(rig.onBottomKey(place).x) - 12, middle + 1, 24, withC.getHeight() - middle - 1}))
            changed.add("bottom " + juce::String(place));
    for (int place = 0; place < 24; ++place)
        if (hasChanged({juce::roundToInt(rig.onTopKey(place).x) - 9, 0, 18, middle - 1}))
            changed.add("top " + juce::String(place));
    // The keys of C and G. The first bottom key is a B, and the first top key an E.
    CHECK(changed.joinIntoString(", ") == "bottom 1, bottom 8, bottom 13, bottom 20, top 3, top 8, top 15, top 20");
}

TEST_CASE("the gold circles stay on every C and look the same on a light and on a dark key")
{
    ColouredRows rig;
    const auto circles = [&] {
        const auto image = rig.picture();
        std::vector<juce::Point<int>> places;
        for (int y = 0; y < image.getHeight(); ++y)
            for (int x = 0; x < image.getWidth(); ++x)
                if (image.getPixelAt(x, y) == look::colour::goldOfC)
                    places.emplace_back(x, y);
        return places;
    };
    const auto withMajor = circles();
    REQUIRE(withMajor.size() > 4 * 40u);
    rig.choose(2, majorScale); // D Major has no C, so its key is dark.
    REQUIRE_FALSE(rig.lightKeys(KeyRow::top).startsWith("C "));
    CHECK(circles() == withMajor);
    rig.choose(5, 0);
    CHECK(circles() == withMajor);
}

TEST_CASE("a key plays and writes its own note, whether it is light or dark")
{
    ColouredRows rig;
    const auto bottom = rig.bottomRow();
    const auto top = rig.topRow();
    REQUIRE(bottom.startsWith("B-0 C-1 C#1 D-1"));
    rig.choose(6, 5); // F# Min7: F# A C# E
    CHECK(rig.bottomRow() == bottom);
    CHECK(rig.topRow() == top);
}

TEST_CASE("root and scale are there again after a restart")
{
    const auto file = juce::File::createTempFile(".settings");
    const auto open = [&] { return std::make_unique<juce::PropertiesFile>(file, juce::PropertiesFile::Options{}); };
    {
        ColouredRows rig(open());
        rig.choose(10, 4);
    }
    CHECK(ColouredRows(open()).chosen() == "Root, A#; Scale or chord, Maj7");
    file.deleteFile();
}

TEST_CASE("a root or a scale that this version does not know counts as C Major")
{
    auto settings = std::make_unique<juce::PropertySet>();
    settings->setValue("keyboard.root", -3);
    settings->setValue("keyboard.scale", "from a later version");
    CHECK(ColouredRows(std::move(settings)).chosen() == "Root, C; Scale or chord, Major");
}

TEST_CASE("Piano shares the root and scale choices with Keytar")
{
    ColouredRows rig;
    CHECK(rig.choice("Root").isVisible());
    CHECK(rig.choice("Scale or chord").isVisible());
    auto& only = find(rig.area, "Scale only");
    CHECK(only.isVisible());
    click(rig.area, "Scale only");
    rig.app.toggles.set(Toggle::twoRowKeyboard, false);
    CHECK_FALSE(only.isVisible());
    CHECK(rig.choice("Root").isVisible());
    CHECK(rig.choice("Scale or chord").isVisible());

    const auto before = rig.pictureOfKeys();
    rig.app.toggles.setRootAndScale({.root = 3, .scale = Scale::seventh});
    const auto after = rig.pictureOfKeys();
    CHECK_FALSE(isSame(before, after, before.getBounds().toFloat()));
}

TEST_CASE("the overview keeps a good size beside the choices")
{
    ColouredRows rig;
    checkButtons(rig.area);
    // At the smallest window, 960 x 600, everything is three quarters as large.
    CHECK(static_cast<float>(rig.range().getWidth()) * 0.75f > 300.0f);
    CHECK(rig.range().getRight() <= rig.choice("Root").getX());
    CHECK(rig.choice("Scale or chord").getRight() <= find(rig.area, "Octave up").getX());
}

TEST_CASE("the selected scale leaves a gap before the arrow")
{
    ColouredRows rig;
    auto& button = rig.choice("Scale or chord");
    for (const float zoom : {0.75f, 1.0f}) {
        const auto picture = [&] { return button.createComponentSnapshot(button.getLocalBounds(), true, zoom); };
        rig.choose(0, 0);
        const auto off = picture();
        for (const auto& info : scaleTable()) {
            CAPTURE(juce::String(info.label));
            CAPTURE(zoom);
            rig.choose(0, static_cast<int>(info.scale));
            const auto selected = picture();
            const auto right = static_cast<float>(button.getWidth());
            CHECK(isSame(off, selected, juce::Rectangle<float>(right - 22, 19, 22, 20) * zoom));
        }
    }
}

TEST_CASE("Keytar offers modes, pentatonics, blues, symmetric and bebop scales")
{
    juce::StringArray labels;
    for (const auto& info : scaleTable())
        labels.add(info.label);
    for (const auto* name : {"Dorian", "Harmonic Minor", "Melodic Minor", "Major Pentatonic", "Minor Blues",
                             "Whole Tone", "Bebop Dominant", "Hirajoshi"})
        CHECK(labels.contains(name));
}

TEST_CASE("Keytar rows, computer letters and MIDI agree for every scale and root")
{
    const Pitch start(60);
    TwoRowLayout layout;
    for (const auto& info : scaleTable())
        for (int root = 0; root < 12; ++root)
            for (const bool only : {false, true}) {
                CAPTURE(juce::String(info.label));
                CAPTURE(root);
                CAPTURE(only);
                const RootAndScale chosen{.root = root, .scale = info.scale};
                layout.setScale(chosen, only);
                const auto letters = computerKeysForTwoRows(start, letterOnUsKeyboard, layout);
                std::vector<Pitch> octave;
                for (int note = 60; note < 72; ++note)
                    if (!only || chosen.contains(Pitch(note)))
                        octave.emplace_back(note);
                const auto firstTop = std::ranges::lower_bound(octave, Pitch(64)) - octave.begin();
                for (const float zoom : {0.75f, 1.0f}) {
                    CAPTURE(zoom);
                    const auto area = iconsequence::layout::areaBounds().keyboard.toFloat().withZeroOrigin() * zoom;
                    const float width = area.getWidth() / static_cast<float>(2 * octave.size() + 1);
                    for (std::size_t i = 0; i < octave.size(); ++i) {
                        const auto x = static_cast<float>(i + 1) * width;
                        const auto bottom = layout.keyAt({x + width / 2, area.getHeight() - 5}, start, area);
                        const auto top = layout.keyAt({x, 5}, start, area);
                        CHECK(bottom == Key(octave[i]));
                        const auto j = i + static_cast<std::size_t>(firstTop);
                        const auto upper = octave[j % octave.size()].value() + (j >= octave.size() ? 12 : 0);
                        CHECK(top == Key(Pitch(upper), KeyRow::top));
                        if (i < 10) {
                            CHECK(letters[i].plays == bottom);
                            CHECK(letters[10 + i].plays == top);
                        }
                        constexpr std::array white{48, 50, 52, 53, 55, 57, 59};
                        if (i < white.size()) {
                            CHECK(layout.keyOfMidi(white[i], start) == bottom);
                            if (i != 2 && i != 6)
                                CHECK(layout.keyOfMidi(white[i] + 1, start) ==
                                      layout.keyAt({x + width, 5}, start, area));
                        }
                    }
                }
            }
}

TEST_CASE("Piano gives every pitch one target in scale order at all roots and at both ends")
{
    PianoLayout layout;
    for (const auto& info : scaleTable())
        for (int root = 0; root < 12; ++root) {
            CAPTURE(juce::String(info.label));
            CAPTURE(root);
            const RootAndScale choice{.root = root, .scale = info.scale};
            layout.setScale(choice);
            const auto scale = info.scale == Scale::off ? RootAndScale{} : choice;
            for (const int from : {36, 60, 120}) {
                const auto start = layout.nearestStart(from);
                const auto span = layout.keysInView(start);
                if (from == 36)
                    CHECK(span.lowest == Pitch(36));
                if (from == 120)
                    CHECK(span.highest == Pitch(120));
                std::vector<int> white, black;
                // The standard piano retains a half black key at the left edge of the highest view.
                if (scale == RootAndScale{} && from == 120)
                    black.push_back(97);
                for (int note = span.lowest.value(); note <= span.highest.value(); ++note)
                    (scale.contains(Pitch(note)) ? white : black).push_back(note);
                for (const int width : {785, 1046}) {
                    const juce::Rectangle<float> area{static_cast<float>(width), 100.0f};
                    juce::Image image(juce::Image::RGB, width, 100, true);
                    {
                        // Direct2D finishes drawing when the graphics context goes out of scope.
                        juce::Graphics g(image);
                        layout.paint(g, start, area, [](Key) { return KeyState{}; });
                    }
                    const auto played = [&](bool dark) {
                        const int y = dark ? 10 : 70;
                        const auto colour = dark ? look::colour::blackKey : look::colour::whiteKey;
                        std::vector<int> notes;
                        bool inside = false;
                        for (int x = 0; x < width; ++x) {
                            const bool onKey = image.getPixelAt(x, y) == colour;
                            if (onKey && !inside) {
                                const juce::Point<float> point{static_cast<float>(x) + 0.5f, static_cast<float>(y)};
                                const auto hit = layout.keyAt(point, start, area);
                                REQUIRE(hit);
                                notes.push_back(hit->pitch.value());
                            }
                            inside = onKey;
                        }
                        return notes;
                    };
                    CHECK(played(false) == white);
                    CHECK(played(true) == black);
                }
            }
        }
}
