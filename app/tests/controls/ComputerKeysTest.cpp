#include "../Messages.h"
#include "Checks.h"
#include "KeyboardRig.h"

#include "keyboard/ComputerKeyboard.h"
#include "keyboard/ComputerKeys.h"

#include <array>
#include <string_view>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr std::string_view places = "QWASDFGHJKL;ZXCVBNM,./";

struct ComputerKeyboard {
    const char* name;
    std::u32string_view letters; // In the order of the places.

    char32_t operator()(char place) const { return letters[places.find(place)]; }
    int keyAt(char place) const { return static_cast<int>((*this)(place)); }
};

constexpr ComputerKeyboard us{"US", U"qwasdfghjkl;zxcvbnm,./"};
constexpr ComputerKeyboard german{"German", U"qwasdfghjkl\u00f6yxcvbnm,.-"};
constexpr ComputerKeyboard french{"French", U"azqsdfghjklmwxcvbn,;:!"};
constexpr std::array keyboards{us, german, french};

struct TypingRig : KeyboardRig {
    explicit TypingRig(const std::function<char32_t(char)>& letterAt)
        : KeyboardRig(std::make_unique<juce::PropertySet>(), letterAt)
    {
        app.toggles.set(Toggle::twoRowKeyboard, true);
        app.toggles.setComputerKeysPlayNotes(true);
    }

    /// The notes that these keys of the computer write.
    juce::String notesOf(std::string_view keyPlaces, const ComputerKeyboard& keyboard)
    {
        juce::StringArray notes;
        for (const char place : keyPlaces)
            notes.add(noteOf(keyboard.keyAt(place)));
        return notes.joinIntoString(" ");
    }
    juce::String noteOf(int key)
    {
        if (app.editor.canUndo())
            app.workspace.undo();
        deliverChanges();
        const bool isUsed = type(key);
        letGo();
        const Note* note = noteAt(0, 0);
        if (note == nullptr)
            return isUsed ? "nothing" : "unused";
        return piano::nameOf(note->pitch);
    }

    juce::Image pictureOfKeys()
    {
        auto& keys = find<Piano>(area, "Two rows of keys");
        return keys.createComponentSnapshot(keys.getLocalBounds());
    }
};

juce::String labelsOn(const std::function<char32_t(char)>& letterAt)
{
    juce::StringArray labels;
    for (const auto& key : computerKeysForTwoRows(Pitch(48), letterAt))
        labels.add(key.label);
    return labels.joinIntoString(" ");
}

bool isSame(const juce::Image& one, const juce::Image& other, juce::Rectangle<float> part)
{
    const auto pixels = part.getSmallestIntegerContainer().getIntersection(one.getBounds());
    for (int y = pixels.getY(); y < pixels.getBottom(); ++y)
        for (int x = pixels.getX(); x < pixels.getRight(); ++x)
            if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                return false;
    return true;
}

} // namespace

TEST_CASE(
    "on every keyboard, the lowest row of letters plays the bottom row from the C on, and the next one the top row")
{
    for (const auto& keyboard : keyboards) {
        CAPTURE(keyboard.name);
        TypingRig rig(keyboard);
        REQUIRE(rig.range().getDescription() == "B-0 to D#3");
        CHECK(rig.notesOf("ZXCVBNM,./", keyboard) == "C-1 C#1 D-1 D#1 E-1 F-1 F#1 G-1 G#1 A-1");
        CHECK(rig.notesOf("ASDFGHJKL;", keyboard) == "E-1 F-1 F#1 G-1 G#1 A-1 A#1 B-1 C-2 C#2");
    }
}

TEST_CASE("the places of Q and W change the octave of the two rows, and the button names their letters")
{
    for (const auto& keyboard : keyboards) {
        CAPTURE(keyboard.name);
        TypingRig rig(keyboard);
        CHECK(rig.noteOf(keyboard.keyAt('W')) == "nothing");
        CHECK(rig.range().getDescription() == "B-1 to D#4");
        CHECK(rig.notesOf("ZA", keyboard) == "C-2 E-2");
        CHECK(rig.noteOf(keyboard.keyAt('Q')) == "nothing");
        CHECK(rig.noteOf(keyboard.keyAt('Q')) == "nothing");
        CHECK(rig.range().getDescription() == "C-0 to D#2");
        CHECK(rig.notesOf("ZA", keyboard) == "C-0 E-0");
    }
    const auto explanationWith = [](const ComputerKeyboard& keyboard) {
        TypingRig rig(keyboard);
        return find(rig.area, "Computer keys").getTooltip();
    };
    CHECK(explanationWith(us).contains(" Q and W change the octave"));
    CHECK(explanationWith(german).contains(" Q and W change the octave"));
    CHECK(explanationWith(french).contains(" A and Z change the octave"));
}

TEST_CASE("in the highest octave, letters after C-7 play nothing")
{
    TypingRig rig(us);
    while (find(rig.area, "Octave up").isEnabled())
        click(rig.area, "Octave up");
    CHECK(rig.notesOf("ZXCVBNM,./", us) == "C-5 C#5 D-5 D#5 E-5 F-5 F#5 G-5 G#5 A-5");
    CHECK(rig.notesOf("ASDFGHJKL;", us) == "E-5 F-5 F#5 G-5 G#5 A-5 A#5 B-5 C-6 C#6");
}

TEST_CASE("capitals play the same notes, and keys of another place none")
{
    TypingRig rig(german);
    CHECK(rig.noteOf('Y') == "C-1");
    CHECK(rig.noteOf(0xd6) == "C#2");   // A capital ö.
    CHECK(rig.noteOf('z') == "unused"); // It stands where a US keyboard has Y.
    for (const int key : {'e', 'u', 'p', '1', '+'}) {
        CAPTURE(key);
        CHECK(rig.noteOf(key) == "unused");
    }
}

TEST_CASE("a letter held while the octave changes goes on, and plays the new octave when it is pressed again")
{
    TypingRig rig(us);
    CHECK(rig.type('z'));
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(48));
    CHECK(rig.type('w'));
    CHECK(rig.range().getDescription() == "B-1 to D#4");
    CHECK(rig.type('z')); // The key repeats while it is held.
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(48));
    rig.runSteps(4);
    CHECK(rig.run(1000) > silent);
    rig.letGo();
    rig.runSteps(1);
    CHECK(rig.run(1000) < silent);
    CHECK(rig.noteOf('z') == "C-2");
}

TEST_CASE("with Computer off, no letter plays the two rows, and shortcuts are left to others")
{
    TypingRig rig(us);
    for (const auto modifier : {juce::ModifierKeys::commandModifier, juce::ModifierKeys::ctrlModifier,
                                juce::ModifierKeys::altModifier, juce::ModifierKeys::shiftModifier})
        for (const char32_t letter : us.letters)
            CHECK_FALSE(rig.area.windowKeys().keyPressed({static_cast<int>(letter), modifier, 0}, nullptr));

    rig.app.toggles.setComputerKeysPlayNotes(false);
    for (const char32_t letter : us.letters)
        CHECK_FALSE(rig.type(static_cast<int>(letter)));
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("the piano goes by the letter on every keyboard")
{
    for (const auto& keyboard : keyboards) {
        CAPTURE(keyboard.name);
        TypingRig rig(keyboard);
        rig.app.toggles.set(Toggle::twoRowKeyboard, false);
        juce::StringArray notes;
        for (const char letter : std::string_view("awsedftgyhujkolp;"))
            notes.add(rig.noteOf(letter));
        CHECK(notes.joinIntoString(" ") == "C-1 C#1 D-1 D#1 E-1 F-1 F#1 G-1 G#1 A-1 A#1 B-1 C-2 C#2 D-2 D#2 E-2");
        for (const char letter : std::string_view("qrivbnm,./"))
            CHECK(rig.noteOf(letter) == "unused");
        CHECK(rig.noteOf('x') == "nothing");
        CHECK(rig.noteOf('a') == "C-2");
        CHECK(rig.noteOf('z') == "nothing");
        CHECK(rig.noteOf('a') == "C-1");
        CHECK(find(rig.area, "Computer keys").getTooltip().contains(" Z and X change the octave"));
    }
}

TEST_CASE("each key shows the letter that this keyboard has at its place")
{
    CHECK(labelsOn(us) == "Z X C V B N M , . / A S D F G H J K L ; Q W");
    CHECK(labelsOn(german) == juce::String::fromUTF8("Y X C V B N M , . - A S D F G H J K L \xc3\x96 Q W"));
    CHECK(labelsOn(french) == "W X C V B N , ; : ! Q S D F G H J K L M A Z");

    // Another keyboard changes the picture of just those keys that have another letter there.
    const auto usual = TypingRig(us).pictureOfKeys();
    const float wide = static_cast<float>(usual.getWidth()) / 25.0f;
    const auto middle = static_cast<float>(usual.getHeight()) * 0.56f; // The lower edge of the narrow keys.
    const auto changedKeys = [&](const ComputerKeyboard& keyboard) {
        const auto other = TypingRig(keyboard).pictureOfKeys();
        juce::StringArray changed;
        for (int place = 0; place < 25; ++place)
            if (const float left = static_cast<float>(place) * wide;
                !isSame(usual, other, {left + 1, middle + 1, wide - 2, middle * 0.75f}))
                changed.add("bottom " + juce::String(place));
        for (int place = 0; place < 24; ++place)
            if (const float line = static_cast<float>(place + 1) * wide;
                !isSame(usual, other, {line - wide / 4, 0, wide / 2, middle - 1}))
                changed.add("top " + juce::String(place));
        return changed.joinIntoString(", ");
    };
    CHECK(changedKeys(us) == "");
    CHECK(changedKeys(german) == "bottom 1, bottom 10, top 9");
    CHECK(changedKeys(french) == "bottom 1, bottom 7, bottom 8, bottom 9, bottom 10, top 0, top 9");
}

TEST_CASE("when somebody chooses another keyboard while the app runs, the letters follow")
{
    ComputerKeyboard inUse = us;
    TypingRig rig([&inUse](char place) { return inUse(place); });
    REQUIRE(rig.noteOf('z') == "C-1");
    const auto before = rig.pictureOfKeys();
    inUse = german;
    CHECK(rig.noteOf('y') == "C-1"); // At once.
    CHECK(rig.noteOf('z') == "unused");
    Rig::waitForTimers(1100);
    const auto after = rig.pictureOfKeys();
    const auto fresh = TypingRig(german).pictureOfKeys();
    const auto everything = after.getBounds().toFloat();
    CHECK_FALSE(isSame(after, before, everything));
    CHECK(isSame(after, fresh, everything));
}

TEST_CASE("a keyboard that the system knows nothing about counts as a US one")
{
    TypingRig rig([](char) { return U'\0'; });
    CHECK(rig.noteOf('z') == "C-1");
    CHECK(rig.noteOf('a') == "E-1");
    CHECK(rig.noteOf('w') == "nothing");
    CHECK(rig.range().getDescription() == "B-1 to D#4");
}

#if JUCE_MAC || JUCE_WINDOWS
TEST_CASE("the system itself says what stands on a US, a German and a French keyboard")
{
    const auto labelsOnSystems = [](const char* keyboard) {
        return labelsOn([keyboard](char place) { return systemLetterAt(place, keyboard); });
    };
#if JUCE_MAC
    CHECK(labelsOnSystems("com.apple.keylayout.US") == labelsOn(us));
    CHECK(labelsOnSystems("com.apple.keylayout.German") == labelsOn(german));
    CHECK(labelsOnSystems("com.apple.keylayout.French") ==
          labelsOn(french).replace("!", "=")); // Apple's has a = there.
#else
    CHECK(labelsOnSystems("00000409") == labelsOn(us));
    CHECK(labelsOnSystems("00000407") == labelsOn(german));
    CHECK(labelsOnSystems("0000040C") == labelsOn(french));
#endif
    CHECK(systemLetterAt('Z') != 0); // The one in use.
}

TEST_CASE("the area asks the system when nobody brings a keyboard")
{
    Rig rig;
    KeyboardArea area{rig.app};
    rig.app.toggles.set(Toggle::twoRowKeyboard, true);
    rig.app.toggles.setComputerKeysPlayNotes(true);
    area.windowKeys().isKeyDown = [](int) { return true; };
    const auto keys = computerKeysForTwoRows(Pitch(48), [](char place) { return systemLetterAt(place); });
    CHECK(area.windowKeys().keyPressed(juce::KeyPress(keys.front().keyCode), nullptr));
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(48));
}
#endif

#if JUCE_WINDOWS
// JUCE reports a key by its letter. To see whether it is still down, it asks Windows for the key of that letter.
TEST_CASE("Windows finds the held key again from its letter, on a US, a German and a French keyboard")
{
    constexpr std::array<UINT, places.size()> scanCodes{0x10, 0x11, 0x1e, 0x1f, 0x20, 0x21, 0x22, 0x23,
                                                        0x24, 0x25, 0x26, 0x27, 0x2c, 0x2d, 0x2e, 0x2f,
                                                        0x30, 0x31, 0x32, 0x33, 0x34, 0x35};
    std::array<HKL, 32> inUse{};
    GetKeyboardLayoutList(static_cast<int>(inUse.size()), inUse.data());
    for (const char* name : {"00000409", "00000407", "0000040C"}) {
        const HKL keyboard = LoadKeyboardLayoutA(name, KLF_NOTELLSHELL);
        REQUIRE(keyboard != nullptr);
        for (std::size_t index = 0; index < places.size(); ++index) {
            CAPTURE(name);
            CAPTURE(places[index]);
            const UINT held = MapVirtualKeyExW(scanCodes[index], MAPVK_VSC_TO_VK, keyboard);
            const auto letter = static_cast<WCHAR>(LOWORD(MapVirtualKeyExW(held, MAPVK_VK_TO_CHAR, keyboard)));
            REQUIRE(letter != 0);
            CHECK(static_cast<UINT>(VkKeyScanExW(letter, keyboard) & 0xff) == held);
        }
        if (std::ranges::find(inUse, keyboard) == inUse.end())
            UnloadKeyboardLayout(keyboard); // Or it would stay in the person's list of keyboards.
    }
}
#endif
