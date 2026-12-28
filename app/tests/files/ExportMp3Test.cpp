#include "ExportRig.h"
#include "FileToDelete.h"
#include "Mp3Tag.h"

#include <iostream>

using namespace iconsequence;
using juce::KeyPress;
using test::atEachPageSize;
using test::bytesOf;
using test::DeskRig;
using test::ExportPage;
using test::offeredBy;
using test::readWav;
using test::SettingsFile;
using test::tune;

namespace {
const juce::String wavFile = "WAV";
const juce::String mp3File = "MP3, a much smaller file";
const juce::String wavQuality = "24-bit, for editing in another program";
const juce::String high = "High, 320 kbps";
const juce::String medium = "Medium, 192 kbps";
const juce::String smallFile = "Small file, 128 kbps";

const KeyPress returnKey{KeyPress::returnKey}, tabKey{KeyPress::tabKey}, rightKey{KeyPress::rightKey},
    leftKey{KeyPress::leftKey};

constexpr ExportChoices asMp3{.format = ExportFormat::mp3};

using MadeEncoder = Result<std::unique_ptr<Mp3Encoder>>;

// What export/mp3 says on a Mac, and on an edition of Windows without the encoder.
const Error noneOnMac{ErrorKind::encoderMissing, "This computer cannot make MP3 files yet. WAV works."};
const Error noneOnWindows{ErrorKind::encoderMissing,
                          "This edition of Windows has no MP3 encoder. WAV works. To add MP3, install Microsoft's free "
                          "Media Feature Pack and restart the computer."};

// Keeps the qualities that the app asks an encoder for.
struct Mp3Page : ExportPage {
    explicit Mp3Page(juce::Point<int> size = {1280, 800}) : ExportPage(size)
    {
        mp3EncoderMaker = [this, usual = mp3EncoderMaker](int kilobits) {
            askedFor.push_back(kilobits);
            return usual(kilobits);
        };
    }

    std::vector<int> askedFor;
    const juce::File mp3 = folders.exports.getChildFile("Night bus.mp3");
};

bool shows(ExportPage& rig, const juce::String& text)
{
    const auto& button = rig.button(text);
    return button.getParentComponent()->isVisible() && button.isVisible();
}

const juce::String helpPage = "https://example.com/";

ExportOffer offerWithHelp()
{
    ExportOffer offer{asMp3, noneOnWindows};
    offer.mp3Help = juce::URL{helpPage};
    return offer;
}

// The window before an export, with the button for Microsoft's page. No browser opens. This keeps what it would get.
struct HelpRig {
    HelpRig()
    {
        box.setSize(1280, 800);
        window.emplace(box);
    }

    std::vector<juce::String> opened;
    const juce::ScopedValueSetter<std::function<bool(const juce::URL&)>> browser{
        OtherPrograms::openPage, [this](const juce::URL& page) {
            opened.push_back(page.toString(true));
            return true;
        }};
    QuestionBox box{questions::exportSong(offerWithHelp())};
    const juce::Button& help = test::PageRig::button(box, "Open Microsoft's page");
    const juce::Button& exporting = test::PageRig::button(box, "Export");
    std::optional<test::HiddenWindow> window;
};

// The samples of a 16-bit WAV, which come last in the file.
std::vector<char> samplesIn(const std::vector<char>& wav, std::int64_t frames)
{
    const auto bytes =
        static_cast<std::ptrdiff_t>(wavBytes(frames, WavQuality::bits16) - wavBytes(0, WavQuality::bits16));
    const std::string all{wav.begin(), wav.end()};
    const auto start = static_cast<std::ptrdiff_t>(all.find("data")) + 8;
    REQUIRE(start + bytes <= std::ssize(wav));
    return {wav.begin() + start, wav.begin() + start + bytes};
}

struct Heard {
    double seconds;
    float decibels;
};

Heard heardIn(const juce::AudioBuffer<float>& sound)
{
    const auto frames = sound.getNumSamples();
    return {frames / 44100.0, juce::Decibels::gainToDecibels(sound.getRMSLevel(0, 0, frames))};
}

// Read by JUCE's own decoder, which needs nothing from the computer.
juce::AudioBuffer<float> readMp3(const juce::File& file)
{
    juce::MP3AudioFormat format;
    const std::unique_ptr<juce::AudioFormatReader> reader{
        format.createReaderFor(new juce::FileInputStream{file}, true)};
    REQUIRE(reader != nullptr);
    CHECK(reader->sampleRate == 44100);
    CHECK(reader->numChannels == 2);
    juce::AudioBuffer<float> sound{2, static_cast<int>(reader->lengthInSamples)};
    // JUCE works the length out from the size, so the last moment may be missing. It is silent then.
    reader->read(&sound, 0, sound.getNumSamples(), 0, true, true);
    return sound;
}

constexpr int framesOfHalf = 4 * 44100 * 60 / 180 / 4; // 4 steps at 180 beats per minute.

// Four tones: another one on each side, and two others in the second half.
Song fourTones()
{
    auto song = test::songCalled("Night bus");
    song.masterVolume = Volume{70};
    song.tempo = Tempo{180};
    song.instruments = {Instrument{.name = "Left", .controls = {{"pan", -100.0}}},
                        Instrument{.name = "Right", .controls = {{"pan", 100.0}}}};
    auto& pattern = song.patterns[0];
    pattern.at({0, 0}) = Note{.pitch = Pitch{48}, .instrument = InstrumentNumber{1}};
    pattern.at({1, 0}) = Note{.pitch = Pitch{55}, .instrument = InstrumentNumber{2}};
    pattern.at({0, 4}) = Note{.pitch = Pitch{62}, .instrument = InstrumentNumber{1}};
    pattern.at({1, 4}) = Note{.pitch = Pitch{69}, .instrument = InstrumentNumber{2}};
    pattern.at({3, 8}) = PatternBreak{};
    return song;
}

// One of the four tones, wherever the sound begins in the file.
struct Tone {
    int side, half;
    const float* in(const juce::AudioBuffer<float>& sound, int gap) const
    {
        REQUIRE(gap + (half + 1) * framesOfHalf <= sound.getNumSamples());
        return sound.getReadPointer(side, gap + half * framesOfHalf);
    }
};
constexpr std::array<Tone, 4> allTones{{{0, 0}, {1, 0}, {0, 1}, {1, 1}}};

// From 0, nothing in common, to 1, the same sound at any volume. Below 0, the sound is upside down.
double likeness(const float* one, const float* other)
{
    double both = 0, ones = 0, others = 0;
    for (int i = 0; i < framesOfHalf; ++i) {
        both += double{one[i]} * other[i];
        ones += double{one[i]} * one[i];
        others += double{other[i]} * other[i];
    }
    return ones > 0 && others > 0 ? both / std::sqrt(ones * others) : 0;
}

// How loud one side is in this stretch, in decibels. It is silent behind the end of the file.
float loudness(const juce::AudioBuffer<float>& sound, int side, int start, int frames)
{
    double sum = 0;
    for (int i = start; i < std::min(start + frames, sound.getNumSamples()); ++i)
        sum += juce::square(double{sound.getSample(side, i)});
    return static_cast<float>(juce::Decibels::gainToDecibels(std::sqrt(sum / frames)));
}

// The short silence that every MP3 begins with, in frames.
int gapBefore(const juce::AudioBuffer<float>& wav, const juce::AudioBuffer<float>& mp3)
{
    constexpr int longest = 4410;
    const auto first = allTones.front();
    int best = 0;
    double most = 0;
    for (int gap = 0; gap <= longest; ++gap)
        if (const auto now = likeness(first.in(wav, 0), first.in(mp3, gap)); now > most) {
            most = now;
            best = gap;
        }
    return best;
}
} // namespace

TEST_CASE("the mouse picks MP3 and its quality, which takes the place of the one for WAV")
{
    atEachPageSize([](juce::Point<int> size) {
        Mp3Page rig{size};
        rig.openWindow();
        CHECK(rig.isOn(wavFile));
        CHECK(shows(rig, wavQuality));
        CHECK_FALSE(shows(rig, high));

        rig.click(rig.button(mp3File));
        CHECK(rig.isOn(mp3File));
        CHECK_FALSE(rig.isOn(wavFile));
        CHECK_FALSE(shows(rig, wavQuality));
        CHECK(rig.isOn(high)); // At first.
        for (const auto& text : {wavFile, mp3File, high, medium, smallFile}) {
            CAPTURE(text);
            const auto& button = rig.button(text);
            CHECK(shows(rig, text));
            CHECK(button.getHeight() >= look::size::touchTarget);
            CHECK(juce::GlyphArrangement::getStringWidthInt(look::font::body(), text) < button.getWidth() - 12);
        }

        auto kilobits = 320;
        SUBCASE("High") {}
        SUBCASE("Medium")
        {
            rig.click(rig.button(medium));
            kilobits = 192;
        }
        SUBCASE("Small file")
        {
            rig.click(rig.button(smallFile));
            kilobits = 128;
        }
        SUBCASE("back to WAV")
        {
            rig.click(rig.button(wavFile));
            CHECK(shows(rig, wavQuality));
            CHECK_FALSE(shows(rig, high));
            rig.rest();
            rig.click(rig.button("Export"));
            CHECK(rig.windows->heading == "Export WAV");
            CHECK(rig.windows->startedAt == rig.wav);
            return;
        }
        rig.rest();
        rig.click(rig.button("Export"));
        CHECK(rig.windows->heading == "Export MP3");
        CHECK(rig.windows->startedAt == rig.mp3);
        rig.windows->choose(rig.mp3);
        rig.settle();
        CHECK(rig.asked().contains("Exported"));
        CHECK(rig.mp3.existsAsFile());
        CHECK(rig.askedFor.back() == kilobits);
    });
}

TEST_CASE("the keyboard picks MP3 and its quality")
{
    atEachPageSize([](juce::Point<int> size) {
        Mp3Page rig{size};
        rig.openWindow();
        rig.type(tabKey);
        rig.type(tabKey); // Goes round to the top.
        rig.type(rightKey);
        CHECK(rig.isOn(mp3File));
        rig.type(tabKey);
        rig.type(rightKey);
        CHECK(rig.isOn(medium));
        rig.type(rightKey);
        CHECK(rig.isOn(smallFile));
        CHECK(offeredBy(rig) == ExportChoices{.format = ExportFormat::mp3, .mp3Quality = Mp3Quality::smallFile});
        rig.rest();
        rig.type(returnKey);
        CHECK(rig.box() == nullptr);
        CHECK(rig.windows->heading == "Export MP3");
    });
}

TEST_CASE("a screen reader picks an option in every row, can go back, and hears what is chosen")
{
    using Action = juce::AccessibilityActionType;
    Mp3Page rig;
    rig.openWindow();
    const auto pick = [&rig](Action action, const juce::String& text) {
        const auto handler = static_cast<juce::Component&>(rig.button(text)).createAccessibilityHandler();
        REQUIRE(handler->getActions().invoke(action));
        rig.settle();
    };
    const auto rowOf = [&rig](const juce::String& text) {
        return rig.button(text).getParentComponent()->createAccessibilityHandler();
    };
    const std::vector<std::vector<juce::String>> rows{
        {wavFile, mp3File},
        {"16-bit", wavQuality},
        {high, medium, smallFile},
        {"Let the last sounds fade out", "Stop exactly at the last step"},
    };
    for (const auto action : {Action::toggle, Action::press})
        for (const auto& row : rows) {
            pick(action, row == rows[2] ? mp3File : wavFile); // So that the row shows.
            for (const auto& chosen : {row.back(), row.front(), row[1], row.front()}) {
                CAPTURE(chosen);
                pick(action, chosen);
                for (const auto& option : row)
                    CHECK(rig.isOn(option) == (option == chosen));
                const auto reader = rowOf(chosen);
                REQUIRE(reader->getValueInterface() != nullptr);
                CHECK(reader->getValueInterface()->getCurrentValueAsString() == chosen);
            }
        }
    CHECK(offeredBy(rig) == ExportChoices{});

    pick(Action::toggle, wavQuality);
    pick(Action::toggle, "Stop exactly at the last step");
    CHECK(offeredBy(rig) == ExportChoices{.wavQuality = WavQuality::bits24, .songEnd = SongEnd::stopAtLastStep});
}

TEST_CASE("an MP3 is made from the same sound as a 16-bit WAV, with the title, the author and the cover")
{
    auto choices = asMp3;
    SUBCASE("the sounds fade out") {}
    SUBCASE("the song stops at the last step")
    {
        choices.songEnd = SongEnd::stopAtLastStep;
    }
    test::Exporting<DeskRig> rig;
    const auto mp3 = rig.folders.exports.getChildFile("Night bus.mp3");
    rig.exportTo(mp3, choices);
    rig.answer("OK");
    rig.exportTo(rig.wav, ExportChoices{.songEnd = choices.songEnd});

    const auto frames = test::readWav(rig.wav).sound.getNumSamples();
    auto tags = tagsOf(tune());
    tags.cover = songCover(tune(), songs::digitShapes(), *look::palette());
    REQUIRE(tags.cover.size() > 0);
    auto expected = test::tagFor(tags);
    const auto samples = samplesIn(bytesOf(rig.wav), frames);
    expected.insert(expected.end(), samples.begin(), samples.end());
    CHECK(bytesOf(mp3) == expected);
}

TEST_CASE("the app remembers MP3 after a restart, and each kind of file keeps its quality")
{
    const SettingsFile settings;
    const ExportChoices chosen{.format = ExportFormat::mp3,
                               .wavQuality = WavQuality::bits24,
                               .mp3Quality = Mp3Quality::smallFile,
                               .songEnd = SongEnd::stopAtLastStep};
    {
        test::Exporting<DeskRig> rig{tune(), settings.open()};
        rig.exportTo(rig.folders.exports.getChildFile("Night bus.mp3"), chosen);
    }
    test::Exporting<DeskRig> rig{tune(), settings.open()};
    rig.desk.exportSound();
    CHECK(offeredBy(rig) == chosen);
}

TEST_CASE("a computer without an MP3 encoder says why, and makes a WAV")
{
    const auto check = [](const Error& why) {
        atEachPageSize([&why](juce::Point<int> size) {
            Mp3Page rig{size};
            rig.mp3EncoderMaker = [&why](int) -> MadeEncoder { return why; };
            rememberExportChoices({}, asMp3, rig.app.settings); // As after a move to this computer.
            rig.openWindow();
            CHECK(rig.desk.question()->exportOffer->whyNoMp3 == juce::String{why.message});
            CHECK(rig.isOn(wavFile));
            CHECK_FALSE(rig.button(mp3File).isEnabled());
            CHECK(rig.button(mp3File).getParentComponent()->getDescription() == juce::String{why.message});
            CHECK(rig.box()->getLocalBounds().contains(
                rig.box()->getLocalArea(&rig.button("Export"), rig.button("Export").getLocalBounds())));

            rig.click(rig.button(mp3File));
            rig.type(tabKey);
            rig.type(tabKey);
            CHECK(rig.isOn(wavFile));
            for (const auto& key : {rightKey, leftKey}) { // Past MP3 to MIDI and back.
                rig.type(key);
                CHECK(rig.isOn(wavFile) == (key == leftKey));
                CHECK_FALSE(rig.isOn(mp3File));
            }
            rig.click(rig.button("Stop exactly at the last step"));
            rig.rest();
            rig.type(returnKey);
            REQUIRE(rig.windows->isOpen());
            rig.windows->choose(rig.wav);
            rig.settle();
            CHECK(test::readWav(rig.wav).bits == 16);
            // MP3 is there again with the encoder.
            CHECK(rememberedExportChoices(rig.app.settings) ==
                  ExportChoices{.format = ExportFormat::mp3, .songEnd = SongEnd::stopAtLastStep});
        });
    };
    SUBCASE("a Mac")
    {
        check(noneOnMac);
    }
    SUBCASE("an edition of Windows without it")
    {
        check(noneOnWindows);
    }
}

TEST_CASE("only an edition of Windows without an encoder has a way to get one")
{
    CHECK(ExportOffer{asMp3, std::nullopt}.mp3Help.isEmpty());
    const Error failed{ErrorKind::cannotWrite, "Making the MP3 failed. Try WAV."}; // There is one, and it is broken.
    CHECK(ExportOffer{asMp3, failed}.mp3Help.isEmpty());
#if JUCE_WINDOWS
    CHECK(ExportOffer{asMp3, noneOnWindows}.mp3Help.getDomain() == "support.microsoft.com");
#else
    CHECK(ExportOffer{asMp3, noneOnMac}.mp3Help.isEmpty());
#endif

    ExportOffer offer{asMp3, noneOnWindows};
    const auto isThere = [&offer] {
        ExportChoicesView view{offer};
        return test::PageRig::button(view, "Open Microsoft's page").isVisible();
    };
    offer.mp3Help = juce::URL{};
    CHECK_FALSE(isThere());
    offer.mp3Help = juce::URL{"https://example.com/"};
    CHECK(isThere());
}

TEST_CASE("letting go beside the button for Microsoft's page opens nothing, and the focus stays on Export")
{
    auto source = juce::MouseInputSource::InputSourceType::mouse;
    SUBCASE("with the mouse") {}
#if !JUCE_MAC // A Mac has no touch mouse source.
    SUBCASE("with a finger")
    {
        source = juce::MouseInputSource::InputSourceType::touch;
    }
#endif
    HelpRig rig;
    REQUIRE(rig.exporting.hasKeyboardFocus(false));
    rig.window->press(rig.help, 1000, {}, source);
    REQUIRE(rig.help.isDown());
    CHECK(rig.exporting.hasKeyboardFocus(false));
    rig.window->press(rig.exporting, 1020, {}, source); // Still held, so this is the way there. JUCE needs to see it.
    rig.window->release(rig.exporting, 1050, {}, source);
    test::deliverMessages();
    CHECK(rig.opened.empty());
}

TEST_CASE("a click on the button for Microsoft's page opens that page once")
{
    HelpRig rig;
    rig.window->click(rig.help, 1000);
    test::deliverMessages();
    CHECK(rig.opened == std::vector<juce::String>{helpPage});
}

TEST_CASE("Return exports after the keyboard has picked MIDI, also with the button for Microsoft's page there")
{
    HelpRig rig;
    std::optional<int> answer;
    rig.box.onAnswer = [&answer](int given) { answer = given; };
    const auto type = [&rig](const KeyPress& key) { rig.window->getPeer()->handleKeyPress(key); };
    type(tabKey);
    type(tabKey); // Round to the kind of file.
    type(rightKey);
    REQUIRE(test::PageRig::button(rig.box, "MIDI, only the notes").getToggleState());
    SUBCASE("at once") {}
    SUBCASE("with Tab on to Export")
    {
        type(tabKey);
        CHECK(rig.help.hasKeyboardFocus(false));
        type(tabKey);
        CHECK(rig.exporting.hasKeyboardFocus(false));
    }
    test::letTimeGoBy(600); // Export counts only when the question has been there for half a second.
    type(returnKey);
    test::deliverMessages();
    CHECK(answer == 0); // Export.
    CHECK(rig.opened.empty());
}

TEST_CASE("the focus stays in the window when the other kind of file takes the place of its row")
{
    Mp3Page rig;
    rig.openWindow();
    for (int times = 0; times < 3; ++times) // Round to the kind of file, and on to the quality.
        rig.type(tabKey);
    REQUIRE(rig.button(wavQuality).getParentComponent()->hasKeyboardFocus(false));
    rig.click(rig.button(mp3File));
    REQUIRE(shows(rig, high));
    CHECK(rig.button(mp3File).getParentComponent()->hasKeyboardFocus(false));
    rig.type(tabKey);
    CHECK(rig.button(high).getParentComponent()->hasKeyboardFocus(false));
    rig.rest();
    rig.type(returnKey);
    CHECK(rig.windows->heading == "Export MP3");
}

TEST_CASE("a row always knows what is chosen, also in the moment in which none of its buttons is on")
{
    Mp3Page rig;
    rig.openWindow();
    auto& chosen = rig.button(wavFile);
    chosen.setToggleState(false, juce::dontSendNotification);
    const auto row = chosen.getParentComponent()->createAccessibilityHandler();
    REQUIRE(row->getValueInterface() != nullptr);
    CHECK(row->getValueInterface()->getCurrentValueAsString() == wavFile);
}

TEST_CASE("this computer's own encoder makes an MP3, or the window says why there is none")
{
    test::Exporting<DeskRig> rig{fourTones()};
    rig.mp3EncoderMaker = makeMp3Encoder;
    rig.desk.exportSound();
    const auto works = canExportMp3();
    CHECK(rig.desk.question()->exportOffer->whyNoMp3 == juce::String{works ? "" : works.error().message});
    rig.answer("Cancel");
    if (!works) {
#if JUCE_WINDOWS
        REQUIRE_FALSE(test::isAtGitHub()); // The Windows there has one. Nobody would see that this was left out.
#endif
        std::cout << "Found out: no MP3 was made, because this computer has no encoder" << std::endl;
        return;
    }

    constexpr auto quality = Mp3Quality::medium;
    const auto mp3 = rig.folders.exports.getChildFile("Night bus.mp3");
    rig.exportTo(mp3, ExportChoices{.format = ExportFormat::mp3, .mp3Quality = quality});
    CHECK(rig.asked().contains("Exported"));
    CHECK(test::coverIn(bytesOf(mp3)).getBounds() == juce::Rectangle{936, 936});
    rig.answer("OK");
    rig.exportTo(rig.wav, ExportChoices{});

    const auto fromMp3 = readMp3(mp3), fromWav = readWav(rig.wav).sound;
    const auto heard = heardIn(fromMp3), expected = heardIn(fromWav);
    CHECK(heard.seconds >= expected.seconds);
    CHECK(heard.seconds < expected.seconds + 0.15); // An MP3 has a little silence around the sound.
    CHECK(std::abs(heard.decibels - expected.decibels) < 1.0f);
    const auto bytesOfSound = static_cast<double>(mp3.getSize() - std::ssize(test::tagOf(bytesOf(mp3))));
    const auto kilobits = bytesOfSound * 8 / 1000 / heard.seconds;
    CHECK(kilobits == doctest::Approx(kilobitsPerSecond(quality)).epsilon(0.05));

    const auto gap = gapBefore(fromWav, fromMp3);
    const auto isAsLoud = [&](int side, int start, int frames) {
        const auto difference = loudness(fromMp3, side, gap + start, frames) - loudness(fromWav, side, start, frames);
        return std::abs(difference) < 1.0f;
    };
    constexpr int lastFrames = 4410; // The last tenth of a second.
    for (const int side : {0, 1})
        CHECK(isAsLoud(side, fromWav.getNumSamples() - lastFrames, lastFrames));

    double leastAlike = 1;
    for (const auto& tone : allTones)
        for (const auto& other : allTones) {
            const auto isSame = tone.side == other.side && tone.half == other.half;
            CAPTURE(tone.side);
            CAPTURE(tone.half);
            CAPTURE(other.side);
            CAPTURE(other.half);
            const auto alike = likeness(tone.in(fromWav, 0), other.in(fromMp3, gap));
            if (!isSame) {
                CHECK(std::abs(alike) < 0.5);
                continue;
            }
            CHECK(alike > 0.9);
            CHECK(isAsLoud(tone.side, tone.half * framesOfHalf, framesOfHalf));
            leastAlike = std::min(leastAlike, alike);
        }

    // The log of a run at GitHub shows the lines that start like this one.
    std::cout << "Found out: MP3 made and read back, " << mp3.getSize() << " bytes, " << kilobitsPerSecond(quality)
              << " kbit/s, " << juce::String{heard.seconds, 2} << " seconds, and the WAV has "
              << juce::String{expected.seconds, 2} << ". Each side and half is at least "
              << juce::roundToInt(leastAlike * 100) << "% like the WAV" << std::endl;
}

TEST_CASE("when the encoder fails partway, the app says so and an older file stays")
{
    class Failing final : public Mp3Encoder {
        Status encode(std::span<const std::int16_t> samples, const ByteReceiver& receive) override
        {
            return ++calls < 3 ? receive(std::as_bytes(samples))
                               : Status{Error{ErrorKind::cannotWrite, "Making the MP3 failed. Try WAV."}};
        }
        Status finish(const ByteReceiver&) override { return Done{}; }
        int calls = 0;
    };
    test::Exporting<DeskRig> rig;
    rig.mp3EncoderMaker = [](int) -> MadeEncoder { return std::unique_ptr<Mp3Encoder>{std::make_unique<Failing>()}; };
    const auto mp3 = rig.folders.exports.getChildFile("Night bus.mp3");
    DeskRig::putOnDisk(mp3, "An older export");
    rig.exportTo(mp3, asMp3); // The system's window has asked whether to replace it.
    CHECK(rig.asked().contains("was not saved"));
    CHECK(rig.askedText().contains("Making the MP3 failed. Try WAV."));
    CHECK(mp3.loadFileAsString() == "An older export");
    CHECK(rig.filesIn(rig.folders.exports) == 1);
    CHECK(rig.scratchFiles() == 0);
}

TEST_CASE("when the encoder has gone since the window opened, the app says so and an older file stays")
{
    test::Exporting<DeskRig> rig;
    const auto mp3 = rig.folders.exports.getChildFile("Night bus.mp3");
    DeskRig::putOnDisk(mp3, "An older export");
    rig.askForName(asMp3);
    rig.mp3EncoderMaker = [](int) -> MadeEncoder { return noneOnWindows; };
    rig.windows->choose(mp3); // The system's window has asked whether to replace it.
    rig.settle();
    CHECK(rig.asked().contains("was not saved"));
    CHECK(rig.askedText().contains(juce::String{noneOnWindows.message}));
    CHECK(mp3.loadFileAsString() == "An older export");
    CHECK(rig.filesIn(rig.folders.exports) == 1);
    CHECK(rig.scratchFiles() == 0);
}

TEST_CASE("an MP3 needs less space than a WAV")
{
    test::Exporting<DeskRig> rig;
    const auto frames = mostFramesOf(tune(), {});
    const auto enoughForMp3 = scratchBytes(frames) + mp3Bytes(frames, Mp3Quality::high);
    REQUIRE(enoughForMp3 + 1'000'000 < scratchBytes(frames) + wavBytes(frames, WavQuality::bits16));
    rig.exportDisk.bytesFree = [=](const auto&) { return enoughForMp3 + 100'000; };
    rig.exportTo(rig.wav, ExportChoices{});
    CHECK(rig.askedText().contains("Not enough space"));
    rig.answer("Cancel");
    rig.exportTo(rig.folders.exports.getChildFile("Night bus.mp3"), asMp3);
    CHECK(rig.asked().contains("Exported"));
}
