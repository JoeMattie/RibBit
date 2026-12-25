#include "../synth/HiddenWindow.h"
#include "ExportRig.h"
#include "PageRig.h"
#include "files/ExportChoices.h"
#include "files/Paths.h"

using namespace iconsequence;
using juce::KeyPress;
using test::DeskRig;
using test::PageRig;
using test::readWav;
using test::tune;

namespace {
const juce::String bits16 = "16-bit";
const juce::String bits24 = "24-bit, for editing in another program";
const juce::String fadeOut = "Let the last sounds fade out";
const juce::String lastStep = "Stop exactly at the last step";

const KeyPress returnKey{KeyPress::returnKey}, escapeKey{KeyPress::escapeKey}, tabKey{KeyPress::tabKey},
    leftKey{KeyPress::leftKey}, rightKey{KeyPress::rightKey};

// tune() has 14 steps, because a break ends it, and 4 of them last for one beat at 180 beats per minute.
constexpr int framesOfTune = 14 * 44100 * 60 / 180 / 4;
constexpr int framesOfFade = 221; // 5 ms are 220.5 frames.

// The two sizes at which every window has to work. The subcases of the test go inside.
template <typename Test>
void atEachPageSize(Test test)
{
    SUBCASE("at the usual size")
    {
        test(juce::Point{1280, 800});
    }
    SUBCASE("at 768 x 480")
    {
        test(juce::Point{768, 480});
    }
}

// The page with the SONG window open. Clicks and keys go the whole way through JUCE, to whatever lies there or has the
// focus by then.
struct ExportPage : test::Exporting<DeskRig> {
    explicit ExportPage(juce::Point<int> size = {1280, 800})
    {
        page.setSize(size.x, size.y);
        window = std::make_unique<test::HiddenWindow>(page);
        click(PageRig::button(page, "Song"));
        REQUIRE(songWindow() != nullptr);
    }

    SongWindow* songWindow() { return test::partOf<SongWindow>(page); }
    QuestionBox* box() { return test::partOf<QuestionBox>(page); }
    juce::Button& button(const juce::String& text)
    {
        REQUIRE(box() != nullptr);
        return PageRig::button(*box(), text);
    }
    bool isOn(const juce::String& text) { return button(text).getToggleState(); }

    void click(const juce::Component& part, juce::Point<int> offset = {}, int millisecondsLater = 5000)
    {
        time += millisecondsLater;
        window->click(part, time, offset);
        settle();
    }
    void type(const KeyPress& key)
    {
        window->getPeer()->handleKeyPress(key);
        window->getPeer()->handleKeyUpOrDown(false);
        settle();
    }
    void openWindow() { click(PageRig::button(*songWindow(), "Export WAV")); }

    juce::int64 time = 1'000'000;
    look::AppLookAndFeel style;
    PageView page{model};
    std::unique_ptr<test::HiddenWindow> window;
};

std::vector<char> bytesOf(const juce::File& file)
{
    juce::MemoryBlock block;
    REQUIRE(file.loadFileAsData(block));
    return {block.begin(), block.end()};
}

// The app's settings in a file, as between two runs.
struct SettingsFile {
    std::unique_ptr<juce::PropertySet> open() const
    {
        return std::make_unique<juce::PropertiesFile>(file, juce::PropertiesFile::Options{});
    }

    test::TemporaryFolder disk;
    juce::File file = disk.folder.getChildFile("test.settings");
};

ExportChoices offeredBy(DeskRig& rig)
{
    REQUIRE(rig.desk.question() != nullptr);
    REQUIRE(rig.desk.question()->exportChoices != nullptr);
    return *rig.desk.question()->exportChoices;
}

// How far any sample is from the whole song, cut off at the last step with a fade over the last 5 ms.
float furthestFromCutOff(const test::Wav& wav, const test::Wav& whole)
{
    float furthest = 0;
    for (const auto side : {0, 1})
        for (int i = 0; i < framesOfTune; ++i) {
            const auto framesLeft = static_cast<float>(framesOfTune - 1 - i);
            const auto wanted = std::min(1.0f, framesLeft / framesOfFade) * whole.sound.getSample(side, i);
            furthest = std::max(furthest, std::abs(wav.sound.getSample(side, i) - wanted));
        }
    return furthest;
}
constexpr float roundingAndDither = 4.0f / 32768;

constexpr ExportChoices atFirst{WavQuality::bits16, SongEnd::soundsFadeOut};
constexpr ExportChoices forLoops{WavQuality::bits24, SongEnd::stopAtLastStep};
} // namespace

TEST_CASE("Export WAV first asks what kind of file to make, and offers the usual one")
{
    atEachPageSize([](juce::Point<int> size) {
        ExportPage rig{size};
        rig.openWindow();
        CHECK_FALSE(rig.windows->isOpen());
        REQUIRE(rig.box() != nullptr);
        CHECK(rig.box()->getTitle() == "Export WAV");
        CHECK(rig.isOn(bits16));
        CHECK_FALSE(rig.isOn(bits24));
        CHECK(rig.isOn(fadeOut));
        CHECK_FALSE(rig.isOn(lastStep));

        for (const auto& text : {bits16, bits24, fadeOut, lastStep, juce::String{"Export"}, juce::String{"Cancel"}}) {
            CAPTURE(text);
            auto& button = rig.button(text);
            CHECK(button.getHeight() >= look::size::touchTarget);
            CHECK(juce::GlyphArrangement::getStringWidthInt(look::font::body(), text) < button.getWidth() - 12);
            CHECK(rig.box()->getLocalBounds().contains(rig.box()->getLocalArea(&button, button.getLocalBounds())));
            CHECK(rig.box()->getComponentAt(rig.box()->getLocalPoint(&button, button.getLocalBounds().getCentre())) ==
                  &button);
            button.setLookAndFeel(&rig.style);
            const auto fill =
                button.createComponentSnapshot(button.getLocalBounds()).getPixelAt(6, button.getHeight() / 2);
            button.setLookAndFeel(nullptr);
            CHECK((fill == look::colour::ribbitGreen) == button.getToggleState());
        }
    });
}

TEST_CASE("the mouse picks what the file is like")
{
    atEachPageSize([](juce::Point<int> size) {
        ExportPage rig{size};
        const auto song = rig.app.editor.snapshot();
        rig.openWindow();
        rig.click(rig.button(bits24));
        CHECK(rig.isOn(bits24));
        CHECK_FALSE(rig.isOn(bits16));
        CHECK(rig.isOn(fadeOut)); // The other row stays as it is.
        rig.click(rig.button(lastStep));
        rig.click(rig.button(lastStep)); // Once more changes nothing.
        CHECK(rig.isOn(lastStep));
        CHECK_FALSE(rig.isOn(fadeOut));
        CHECK(rig.isOn(bits24));

        rig.rest();
        SUBCASE("Export")
        {
            rig.click(rig.button("Export"));
        }
        SUBCASE("Return, which a click on a choice leaves with Export")
        {
            CHECK(rig.button("Export").hasKeyboardFocus(false));
            rig.type(returnKey);
        }
        CHECK(rig.box() == nullptr);
        REQUIRE(rig.windows->isOpen());
        CHECK(rig.windows->heading == "Export WAV");
        rig.windows->choose(rig.wav);
        rig.settle();
        const auto wav = readWav(rig.wav);
        CHECK(wav.bits == 24);
        CHECK(wav.sound.getNumSamples() == framesOfTune);
        CHECK(rig.app.editor.snapshot() == song);
        CHECK_FALSE(rig.app.editor.canUndo());
    });
}

TEST_CASE("the keyboard picks what the file is like, and Return exports from everywhere but Cancel")
{
    atEachPageSize([](juce::Point<int> size) {
        ExportPage rig{size};
        rig.openWindow();
        REQUIRE(rig.button("Export").hasKeyboardFocus(false));
        auto expected = atFirst;
        SUBCASE("at once") {}
        SUBCASE("in the first row")
        {
            rig.type(tabKey);
            CHECK(rig.button("Cancel").hasKeyboardFocus(false));
            rig.type(tabKey); // Goes round to the top.
            rig.type(rightKey);
            CHECK(rig.isOn(bits24));
            CHECK_FALSE(rig.isOn(bits16));
            rig.type(rightKey); // It is the last one.
            CHECK(rig.isOn(bits24));
            expected.wavQuality = WavQuality::bits24;
        }
        SUBCASE("in the second row")
        {
            rig.type(KeyPress{KeyPress::tabKey, juce::ModifierKeys::shiftModifier, 0});
            rig.type(rightKey);
            CHECK(rig.isOn(lastStep));
            CHECK_FALSE(rig.isOn(fadeOut));
            CHECK(rig.isOn(bits16));
            expected.songEnd = SongEnd::stopAtLastStep;
        }
        SUBCASE("there and back")
        {
            rig.type(tabKey);
            rig.type(tabKey);
            rig.type(rightKey);
            rig.type(leftKey);
            rig.type(leftKey);
            CHECK(rig.isOn(bits16));
            CHECK_FALSE(rig.isOn(bits24));
        }
        SUBCASE("after a click beside the box, which takes the focus from Export")
        {
            rig.click(*rig.box(), {0, -350});
            CHECK_FALSE(rig.button("Export").hasKeyboardFocus(false));
        }
        CHECK(offeredBy(rig) == expected);
        rig.rest();
        rig.type(returnKey);
        CHECK(rig.box() == nullptr);
        CHECK(rig.windows->isOpen());
    });
}

TEST_CASE("a screen reader picks an option in both rows, can go back, and hears what is chosen")
{
    using Action = juce::AccessibilityActionType;
    ExportPage rig;
    rig.openWindow();
    const auto pick = [&rig](Action action, const juce::String& text) {
        const auto handler = static_cast<juce::Component&>(rig.button(text)).createAccessibilityHandler();
        REQUIRE(handler->getActions().invoke(action));
        rig.settle();
    };
    const std::vector<std::vector<juce::String>> rows{{bits16, bits24}, {fadeOut, lastStep}};
    for (const auto action : {Action::toggle, Action::press})
        for (const auto& row : rows)
            for (const auto& chosen : {row[1], row[0], row[1], row[0]}) {
                CAPTURE(chosen);
                pick(action, chosen);
                for (const auto& option : row)
                    CHECK(rig.isOn(option) == (option == chosen));
                const auto reader = rig.button(chosen).getParentComponent()->createAccessibilityHandler();
                CHECK(reader->getValueInterface()->getCurrentValueAsString() == chosen);
            }
    CHECK(offeredBy(rig) == ExportChoices{});

    pick(Action::toggle, bits24);
    pick(Action::toggle, lastStep);
    CHECK(offeredBy(rig) == ExportChoices{WavQuality::bits24, SongEnd::stopAtLastStep});
}

namespace {
// Presses that come too early start the wait again, for as long as a double click.
struct UsualDoubleClick {
    UsualDoubleClick() { juce::MouseEvent::setDoubleClickTimeout(500); }
    ~UsualDoubleClick() { juce::MouseEvent::setDoubleClickTimeout(before); }
    const int before = juce::MouseEvent::getDoubleClickTimeout();
};
} // namespace

TEST_CASE("Return exports only after a rest, wherever the focus is")
{
    const UsualDoubleClick doubleClick;
    ExportPage rig;
    rig.openWindow();
    SUBCASE("on Export")
    {
        REQUIRE(rig.button("Export").hasKeyboardFocus(false));
    }
    SUBCASE("on a choice")
    {
        rig.type(KeyPress{KeyPress::tabKey, juce::ModifierKeys::shiftModifier, 0});
        REQUIRE_FALSE(rig.button("Export").hasKeyboardFocus(false));
    }
    SUBCASE("beside the box")
    {
        rig.click(*rig.box(), {0, -350});
        REQUIRE_FALSE(rig.button("Export").hasKeyboardFocus(false));
    }
    for (int number = 1; number <= 4; ++number) {
        CAPTURE(number);
        rig.type(returnKey);
        REQUIRE(rig.box() != nullptr);
        CHECK_FALSE(rig.windows->isOpen());
        juce::Thread::sleep(250);
    }
    rig.rest();
    rig.type(returnKey);
    CHECK(rig.box() == nullptr);
    CHECK(rig.windows->isOpen());
}

TEST_CASE("a Return that is held down since the button before does not export")
{
    const UsualDoubleClick doubleClick;
    ExportPage rig;
    PageRig::button(*rig.songWindow(), "Export WAV").grabKeyboardFocus();
    for (int number = 1; number <= 5; ++number) {
        CAPTURE(number);
        rig.window->getPeer()->handleKeyPress(returnKey);
        rig.settle();
        REQUIRE(rig.box() != nullptr);
        CHECK_FALSE(rig.windows->isOpen());
        juce::Thread::sleep(250);
    }
    rig.window->getPeer()->handleKeyUpOrDown(false);
    rig.rest();
    rig.type(returnKey);
    CHECK(rig.box() == nullptr);
    CHECK(rig.windows->isOpen());
}

TEST_CASE("Escape and Cancel close the window and change nothing")
{
    atEachPageSize([](juce::Point<int> size) {
        ExportPage rig{size};
        rig.app.workspace.togglePlay();
        const auto settings = rig.app.settings.getAllProperties();
        rig.openWindow();
        rig.click(rig.button(bits24));
        rig.click(rig.button(lastStep));
        SUBCASE("Escape")
        {
            rig.type(escapeKey);
        }
        SUBCASE("Escape while a choice has the focus")
        {
            rig.type(KeyPress{KeyPress::tabKey, juce::ModifierKeys::shiftModifier, 0});
            rig.type(escapeKey);
        }
        SUBCASE("a click on Cancel")
        {
            rig.click(rig.button("Cancel"));
        }
        SUBCASE("Return on Cancel")
        {
            rig.type(tabKey);
            REQUIRE(rig.button("Cancel").hasKeyboardFocus(false));
            rig.type(returnKey);
        }
        CHECK(rig.box() == nullptr);
        CHECK(rig.songWindow() != nullptr);
        CHECK_FALSE(rig.windows->isOpen());
        CHECK(rig.desk.runningExport() == nullptr);
        CHECK(rig.app.workspace.isPlaying());
        CHECK(rig.app.settings.getAllProperties() == settings);
        CHECK_FALSE(rig.folders.exports.exists());
        CHECK(rig.scratchFiles() == 0);

        rig.desk.exportWav();
        CHECK(offeredBy(rig) == atFirst);
    });
}

TEST_CASE("the next click of a double click on Export WAV picks nothing")
{
    ExportPage rig;
    const auto& button = PageRig::button(*rig.songWindow(), "Export WAV");
    for (const auto side : {-1, 0, 1}) {
        CAPTURE(side);
        const juce::Point<int> place{side * (button.getWidth() / 2 - 4), 0};
        rig.click(button, place);
        REQUIRE(rig.box() != nullptr);
        rig.click(button, place, 150);
        CHECK(offeredBy(rig) == atFirst);
        CHECK_FALSE(rig.windows->isOpen());
        rig.type(escapeKey);
    }
}

TEST_CASE("both choices reach the file")
{
    // How the song goes on and ends when nothing is cut off.
    test::Exporting<DeskRig> usual;
    usual.exportTo(usual.wav);
    const auto whole = readWav(usual.wav);
    REQUIRE(whole.sound.getNumSamples() > framesOfTune);
    // There is something to cut off.
    REQUIRE(whole.sound.getMagnitude(framesOfTune - framesOfFade, framesOfFade) > 0.02f);

    const auto check = [&](WavQuality quality, int bits) {
        test::Exporting<DeskRig> rig;
        SUBCASE("the sounds fade out")
        {
            rig.exportTo(rig.wav, ExportChoices{quality, SongEnd::soundsFadeOut});
            CHECK(readWav(rig.wav).sound.getNumSamples() == whole.sound.getNumSamples());
        }
        SUBCASE("the song stops at the last step")
        {
            rig.exportTo(rig.wav, ExportChoices{quality, SongEnd::stopAtLastStep});
            const auto wav = readWav(rig.wav);
            REQUIRE(wav.sound.getNumSamples() == framesOfTune);
            CHECK(furthestFromCutOff(wav, whole) <= roundingAndDither);
            for (const auto side : {0, 1})
                CHECK(std::abs(wav.sound.getSample(side, framesOfTune - 1)) <= 1.5f / 32768);
        }
        // What other programs read, at their fixed places: the bytes of a frame and the bits of a sample.
        const auto bytes = bytesOf(rig.wav);
        CHECK(int{bytes.at(32)} == 2 * bits / 8);
        CHECK(int{bytes.at(34)} == bits);
        CHECK(readWav(rig.wav).bits == bits);
    };
    SUBCASE("16 bit")
    {
        check(WavQuality::bits16, 16);
    }
    SUBCASE("24 bit")
    {
        check(WavQuality::bits24, 24);
    }
}

TEST_CASE("an export without touching the choices is the usual file, byte for byte")
{
    test::Exporting<DeskRig> rig;
    rig.exportTo(rig.wav);

    const auto song = tune();
    auto sound = renderForExport(song, {.scratchFolder = pathTo(rig.disk.folder)});
    REQUIRE(sound);
    auto rendered = std::move(sound).value();
    std::vector<char> usual;
    REQUIRE(writeWav(rendered, WavQuality::bits16, tagsOf(song), [&](std::span<const std::byte> bytes) -> Status {
        for (const auto byte : bytes)
            usual.push_back(static_cast<char>(byte));
        return Done{};
    }));
    CHECK(bytesOf(rig.wav) == usual);
}

TEST_CASE("the app remembers the last choice, also after a restart, and for every song")
{
    const SettingsFile settings;
    {
        test::Exporting<DeskRig> rig{tune(), settings.open()};
        rig.exportTo(rig.wav, forLoops);
        rig.answer("OK");
        rig.desk.exportWav();
        CHECK(offeredBy(rig) == forLoops);
    }
    {
        auto other = tune();
        other.name = "Another song";
        test::Exporting<DeskRig> rig{other, settings.open()};
        rig.desk.exportWav();
        CHECK(offeredBy(rig) == forLoops);
        rig.answer("Export"); // Without touching anything.
        rig.windows->choose(rig.wav);
        rig.settle();
        CHECK(readWav(rig.wav).bits == 24);
        CHECK(readWav(rig.wav).sound.getNumSamples() == framesOfTune);
        rig.answer("OK");
        rig.desk.exportWav();
        *rig.desk.question()->exportChoices = atFirst;
        rig.answer("Export"); // The choice counts, also when the system's window is cancelled.
        rig.windows->cancel();
        rig.settle();
    }
    test::Exporting<DeskRig> rig{tune(), settings.open()};
    rig.desk.exportWav();
    CHECK(offeredBy(rig) == atFirst);
}

TEST_CASE("a damaged or an old settings file gives the usual choices")
{
    const SettingsFile settings;
    auto expected = atFirst;
    const auto write = [&](const juce::String& values) {
        REQUIRE(settings.file.replaceWithText("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<PROPERTIES>\n" + values +
                                              "</PROPERTIES>\n"));
    };
    SUBCASE("no file") {}
    SUBCASE("an empty file")
    {
        REQUIRE(settings.file.replaceWithText(""));
    }
    SUBCASE("something else")
    {
        REQUIRE(settings.file.replaceWithText("\x01\x02 not a settings file <<<"));
    }
    SUBCASE("a file that was cut short")
    {
        REQUIRE(settings.file.replaceWithText("<?xml version=\"1.0\"?>\n<PROPERTIES>\n  <VALUE name=\"files.wavQual"));
    }
    SUBCASE("from a version without these choices")
    {
        write("<VALUE name=\"options.playheadStyle\" val=\"box\"/>");
    }
    SUBCASE("words that nobody knows")
    {
        write("<VALUE name=\"files.wavQuality\" val=\"32-bit\"/><VALUE name=\"files.songEnd\" val=\"\"/>");
    }
    SUBCASE("only one of them is damaged")
    {
        write("<VALUE name=\"files.wavQuality\" val=\"24-bitt\"/><VALUE name=\"files.songEnd\" val=\"last step\"/>");
        expected.songEnd = SongEnd::stopAtLastStep;
    }
    test::Exporting<DeskRig> rig{tune(), settings.open()};
    rig.desk.exportWav();
    CHECK(offeredBy(rig) == expected);
}

TEST_CASE("an export that has to ask something goes on with the same choices")
{
    test::Exporting<DeskRig> rig;
    DeskRig::putOnDisk(rig.wav, "An older export");
    rig.exportTo(rig.wav, forLoops, false);
    REQUIRE(rig.asked().contains("There already is a file"));
    auto file = rig.wav;
    SUBCASE("Replace")
    {
        rig.answer("Replace");
    }
    SUBCASE("Other name")
    {
        rig.answer("Other name");
        file = rig.wav.getSiblingFile("Other.wav");
        rig.windows->choose(file);
        rig.settle();
    }
    CHECK(rig.asked().contains("Exported"));
    CHECK(readWav(file).bits == 24);
    CHECK(readWav(file).sound.getNumSamples() == framesOfTune);
}
