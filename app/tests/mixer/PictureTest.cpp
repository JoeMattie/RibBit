#include "../Contrast.h"
#include "../HiddenWindow.h"
#include "../ListsInside.h"
#include "../Messages.h"
#include "../OtherSkin.h"
#include "../TimeGoesBy.h"
#include "../controls/Rig.h"
#include "EqRig.h"
#include "InMadeUpTime.h"
#include "core/edit/AutomationCommands.h"
#include "core/edit/EffectGoalCommands.h"
#include "core/model/Racks.h"
#include "look/Skins.h"
#include "mixer/EffectCard.h"
#include "mixer/MixerPanel.h"
#include "mixer/TrackStrip.h"
#include "mixer/TremoloPicture.h"
#include "mixer/pedals/GlassDelay.h"
#include "mixer/pedals/GrandTouringAmp.h"
#include "synth/instruments/Presets.h"
#include "tests/support/Songs.h"

using namespace iconsequence;

namespace {
// Saves an image for people to look at, when ICONSEQUENCE_PICTURES names a folder.
void keepToLookAt(juce::Component& component, const juce::String& name, float scale = 1.0f)
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    const auto image = component.createComponentSnapshot(component.getLocalBounds(), true, scale);
    const auto file = juce::File{folder}.getChildFile(name + ".png");
    file.deleteFile();
    juce::FileOutputStream stream{file};
    REQUIRE(stream.openedOk());
    REQUIRE(juce::PNGImageFormat{}.writeImageToStream(image, stream));
}

struct AppLook {
    AppLook() { juce::LookAndFeel::setDefaultLookAndFeel(&look); }
    ~AppLook() { juce::LookAndFeel::setDefaultLookAndFeel(nullptr); }
    look::AppLookAndFeel look;
};

juce::Button& buttonWithText(juce::Component& parent, const juce::String& text)
{
    juce::Button* found = nullptr;
    const std::function<void(juce::Component&)> search = [&](juce::Component& component) {
        for (auto* child : component.getChildren()) {
            if (auto* button = dynamic_cast<juce::Button*>(child); button && button->getButtonText() == text)
                found = button;
            search(*child);
        }
    };
    search(parent);
    REQUIRE_MESSAGE(found, "No button says ", text);
    return *found;
}

void openMixerAndShelf(juce::Component& page)
{
    buttonWithText(page, "Mixer").onClick();
    test::click(page, "FX Shelf");
    test::click(page, "RACK");
}

// The only one of its kind on the page.
template <typename Kind>
Kind& partOf(juce::Component& parent)
{
    Kind* found = nullptr;
    const std::function<void(juce::Component&)> search = [&](juce::Component& component) {
        for (auto* child : component.getChildren()) {
            if (auto* part = dynamic_cast<Kind*>(child))
                found = part;
            search(*child);
        }
    };
    search(parent);
    REQUIRE(found != nullptr);
    return *found;
}

// What the page shows in this part of something on it.
juce::Image drawn(juce::Component& page, const juce::Component& owner, juce::Rectangle<int> part, float scale = 1.0f)
{
    return page.createComponentSnapshot(page.getLocalArea(&owner, part), true, scale);
}

// The strongest contrast between what is behind and any pixel.
double strongestContrast(const juce::Image& image, juce::Colour behind)
{
    double strongest = 1;
    for (int y = 0; y < image.getHeight(); ++y)
        for (int x = 0; x < image.getWidth(); ++x)
            strongest = std::max(strongest, test::contrast(behind, image.getPixelAt(x, y)));
    return strongest;
}

// Four parts that come in one after the other, each with an instrument of its own.
Song songToMix()
{
    Song song = songWithFourPatterns();
    song.name = "Night bus";
    song.patterns.clear();
    song.instruments.clear();
    for (int number = 0; number < 2 * rowCount; ++number) {
        const auto name = "Instrument " + std::to_string(number + 1);
        song.instruments.push_back({.name = name, .isDrum = false, .controls = {}});
        const auto colour = look::instrumentColour(1 + 8 * number); // Neighbours look alike.
        song.instruments.back().colour = OwnColour{colour.getRed(), colour.getGreen(), colour.getBlue()};
        auto& pattern = song.patterns.emplace_back();
        pattern.id = patternWithNumber(number);
        pattern.at({0, 0}) = Note{.instrument = InstrumentNumber{number + 1}};
    }
    song.order.clear();
    for (int place = 0; place < 14; ++place) {
        auto& column = song.order.emplace_back();
        for (int row = 0; row < rowCount; ++row)
            if (row == 0 || (place >= 2 * row && place < 14 - row))
                column.at(row) = patternWithNumber(2 * row + place / 4 % 2);
    }
    return song;
}

// A kick on each beat and a bass between them. Both go through the compressor in FX 4 and the filter in FX 5.
Song songForLargeViews()
{
    const auto builtIn = [](std::string_view name) {
        const auto& presets = builtInPresets();
        const auto found = std::ranges::find(presets, name, [](const Preset& each) { return each.sound.name; });
        REQUIRE(found != presets.end());
        return found->sound;
    };
    Song song = songToMix();
    song.instruments[0] = builtIn("Kick");
    song.instruments[1] = builtIn("Round Bass");
    for (int number = 0; number < 2; ++number) {
        auto& pattern = song.patterns[static_cast<size_t>(number)];
        for (int step = 0; step < stepCount; ++step) {
            pattern.at({0, step}) = step % 4 == 0 ? Slot{Note{.instrument = InstrumentNumber{1}}} : Slot{};
            pattern.at({1, step}) = step % 4 != 0 && step % 3 != 0
                                        ? Slot{Note{.pitch = Pitch{36}, .instrument = InstrumentNumber{2}}}
                                        : Slot{};
        }
    }
    song.effects = {Delay{},      Reverb{},      Compressor{.threshold = CompressorThreshold{-20}},
                    Compressor{}, TrackFilter{}, Eq{}};
    song.tracks[0].sends[3] = song.tracks[1].sends[3] = Volume{100};
    song.tracks[0].sends[4] = song.tracks[1].sends[4] = Volume{100};
    song.tracks[4].sends[1] = song.tracks[4].sends[4] = Volume{40};
    return song;
}

// A single kick that goes into a delay in FX 1. The clock is made up, so a step takes five pictures of the page.
struct DelayThatPlays {
    DelayThatPlays(const Delay& delay, juce::String nameOfPictures) : name(std::move(nameOfPictures))
    {
        Song song = songForLargeViews();
        song.tempo = Tempo{60};
        for (int number = 0; number < 2; ++number)
            for (int step = 1; step < stepCount; ++step)
                song.patterns[static_cast<size_t>(number)].at({0, step}) = Slot{};
        song.effects = {delay, Reverb{}, Compressor{}, TubeDrive{}};
        song.tracks[0].sends[0] = Volume{100};
        song.tracks[1].sends[0] = Volume{0};
        REQUIRE(rig.app.workspace.openSong(song).ok());
        page.setSize(1280, 800);
        openMixerAndShelf(page);
        auto& panel = partOf<MixerPanel>(page);
        panel.clock = [this] { return now; };
        panel.showsLessMovement = [] { return false; }; // Whatever this computer is set to.
    }

    void playOn(int pictures)
    {
        std::vector<float> left(2400), right(left.size());
        for (int each = 0; each < pictures; ++each) {
            rig.app.engine.process(left.data(), right.data(), static_cast<int>(left.size()), now);
            rig.model.refreshHeardPlayhead();
            now += std::chrono::milliseconds{50};
            test::letTimeGoBy(60);
        }
        rig.deliverChanges();
    }

    // Gives the tube of the pedal.
    juce::Image keep(const juce::String& moment)
    {
        for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
            page.setSize(size.x, size.y);
            keepToLookAt(page, name + moment + "-" + juce::String(size.x) + "x" + juce::String(size.y));
        }
        auto& pedal = test::find<mixer::EffectCard>(page, "FX 1");
        keepToLookAt(pedal, name + moment, 4.0f);
        return pedal.createComponentSnapshot(mixer::glassDelay()->screen);
    }

    AppLook look;
    juce::String name;
    test::Rig rig;
    PageView page{rig.model};
    LiveEngine::Clock::time_point now = LiveEngine::Clock::now();
};

int brightPixelsOf(const juce::Image& picture)
{
    int bright = 0;
    for (int y = 0; y < picture.getHeight(); ++y)
        for (int x = 0; x < picture.getWidth(); ++x)
            bright += picture.getPixelAt(x, y).getBrightness() > 0.85f ? 1 : 0;
    return bright;
}

constexpr double canBeRead = 4.5; // Between two colours, each of them filling whole pixels.
// A thin stroke of a letter that fills no pixel is paler than its colour. How pale depends on the font of the system
// and on where between the pixels the letter happens to stand. In its own size this much has to be left of it.
constexpr double isLeftOfThinStroke = 3;
constexpr double isLeftOfFaintStroke = 2.5; // The 0% of an effect that no track uses is paler on purpose.
constexpr float untilStrokesFillPixels = 4;
const auto windowSizes = {juce::Point{960, 600}, juce::Point{1280, 800}, juce::Point{1920, 1200}};
} // namespace

TEST_CASE("the Mixer button opens the mixer over the grid, and the settings of the effects under the controls")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    openMixerAndShelf(page);

    auto& fader = test::find<juce::Slider>(page, "Track 1 volume");
    const auto areas = layout::areaBounds();
    CHECK(areas.grid.contains(page.getLocalArea(&fader, fader.getLocalBounds())));
    auto& repeats = test::find<juce::Slider>(page, "FX 1 Delay Repeats");
    CHECK(areas.largePanel.contains(page.getLocalArea(&repeats, repeats.getLocalBounds())));

    const auto type = [&](const juce::String& name, const char* amount) {
        test::find<juce::Label>(page, name + " volume number").setText(amount, juce::sendNotificationSync);
    };
    type("Track 2", "100");
    type("Track 3", "50");
    type("Track 4", "25");
    type("Track 5", "5");
    type("Track 6", "0");
    type("Master", "90");
    type("Tracks 5-8", "70");
    for (const char* name : {"Track 2 mute", "Track 5 solo", "Track 7 mute", "Track 7 solo", "Tracks 13-16 mute"})
        test::click(page, name);
    for (const auto& command : {setEffect(1, Delay{}), setEffect(2, Reverb{})})
        REQUIRE(rig.app.workspace.change(command));
    test::deliverMessages();
    const auto turn = [&](const juce::String& name, int amount) {
        test::find<juce::Slider>(page, name).setValue(amount, juce::sendNotificationSync);
    };
    turn("Track 1 send to FX 1", 25);
    turn("Track 4 send to FX 1", 60);
    turn("Track 4 send to FX 2", 100);
    turn("Track 16 send to FX 3", 8);
    turn("FX 2 Delay Left", EchoSteps{4}.place());
    turn("FX 2 Delay Repeats", 55);
    turn("FX 2 Delay High cut", 20);
    turn("FX 3 Reverb Length", 42);
    test::deliverMessages();
    keepToLookAt(page, "mixer-normal-window");
    page.setSize(960, 600); // The smallest window.
    keepToLookAt(page, "mixer-smallest-window");
    page.setSize(1280, 800);
    keepToLookAt(page, "mixer-sharp-screen", 2.0f);
    page.setSize(1920, 1200);
    keepToLookAt(page, "mixer-large-window");
}

TEST_CASE("pictures of the mixer over a song that plays, with every kind of effect")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    REQUIRE(rig.app.workspace.openSong(songToMix()).ok());
    const std::array volumes{82, 60, 60, 45, 70, 55, 55, 38, 64, 64, 50, 50, 74, 40, 40, 58};
    const Delay longer{.left = EchoSteps{4}, .right = EchoSteps{6}, .repeats = Repeats{55}};
    const Reverb largeRoom{.length = ReverbLength{4200}, .gapSync = true, .gapSteps = ReverbGapSteps{15}};
    const Compressor squashing{.threshold = CompressorThreshold{-36}};
    std::vector<Command> commands{setEffect(1, longer),   setEffect(2, Delay{}),   switchEffect(2, false),
                                  setEffect(3, Reverb{}), setEffect(4, largeRoom), setEffect(5, TrackFilter{}),
                                  setEffect(6, Eq{}),     setEffect(7, squashing), setMuted(7, true),
                                  setEffect(0, Pumper{})};
    for (int track = 0; track < trackCount; ++track)
        commands.push_back(setTrackVolume(track, Volume{volumes.at(static_cast<size_t>(track))}));
    for (const auto& [track, place, amount] :
         {std::tuple{1, 0, 25}, {4, 0, 60}, {5, 0, 35}, {5, 1, 20}, {8, 1, 70}, {9, 1, 45}, {12, 0, 15}, {15, 1, 100},
          {0, 7, 100}, {1, 7, 100}, {2, 7, 100}})
        commands.push_back(setSend(track, place, Volume{amount}));
    for (const auto& command : commands)
        REQUIRE(rig.app.workspace.change(command));
    openMixerAndShelf(page);
    rig.app.workspace.togglePlay();
    for (int part = 0; part < 3; ++part) {
        rig.run(test::Rig::framesPerStep);
        test::letTimeGoBy(50); // The meters move.
    }
    for (const auto& size : windowSizes) {
        page.setSize(size.x, size.y);
        keepToLookAt(page, "mixer-with-song-" + juce::String(size.x) + "x" + juce::String(size.y));
    }
    for (const auto& command :
         {setTrackGroupVolume(0, Volume{65}), setTrackGroupMuted(1, true), setTrackGroupVolume(3, Volume{35})})
        REQUIRE(rig.app.workspace.change(command));
    rig.run(test::Rig::framesPerStep);
    test::letTimeGoBy(50);
    for (const auto& size : windowSizes) {
        page.setSize(size.x, size.y);
        keepToLookAt(page, "mixer-four-tracks-" + juce::String(size.x) + "x" + juce::String(size.y));
    }

    page.setSize(1280, 800);
    for (const auto& [name, which] :
         {std::pair{"last", "Show FX 8 Shark Bite (Compressor)"}, {"further", "Show FX 6 Hot Toad (Filter)"},
          {"middle", "Show FX 4 Deep Ocean (Reverb)"}}) {
        test::find<juce::Button>(page, which).onClick(); // They are out of view until then.
        test::letTimeGoBy(300);
        rig.run(test::Rig::framesPerStep);
        test::letTimeGoBy(50);
        const auto picture = "mixer-" + juce::String(name) + "-effects-";
        keepToLookAt(page, picture + "1280x800");
        keepToLookAt(page, picture + "sharp-screen", 2.0f);
    }
    page.setSize(960, 600);
    const test::SkinForATest usualAfterwards{{}};
    for (const auto& [name, skin] : look::readyMadeSkins()) {
        look::changeSkin(skin, page); // While the mixer is open.
        keepToLookAt(page, "mixer-" + name + "-960x600");
    }
}

TEST_CASE("pictures of the mixer with a tube drive beside other effects")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    REQUIRE(rig.app.workspace.openSong(songToMix()).ok());
    const TubeDrive tube{.drive = TubeDriveAmount{68},
                         .tone = TubeDriveTone{54},
                         .volume = TubeDriveVolume{0},
                         .cleanBass = TubeDriveBass{150},
                         .mode = TubeDrive::Mode::tube};
    TubeDrive tape = tube;
    tape.mode = TubeDrive::Mode::tape;
    TubeDrive transistor = tube;
    transistor.mode = TubeDrive::Mode::transistor;
    TubeDrive off = tape;
    off.isOn = false;
    for (const auto& command :
         {setEffect(0, tape), setEffect(1, Delay{}), setEffect(2, Reverb{}), setEffect(3, off),
          setSend(0, 0, Volume{100}), setSend(4, 0, Volume{60}), setSend(4, 1, Volume{35})})
        REQUIRE(rig.app.workspace.change(command));
    openMixerAndShelf(page);
    page.setSize(1280, 800);
    test::deliverMessages();
    auto& card = test::find<mixer::EffectCard>(page, "FX 1");
    for (const auto& [name, state] : std::vector<std::pair<const char*, TubeDrive>>{
             {"tube", tube}, {"tape", tape}, {"transistor", transistor}, {"off", off}}) {
        REQUIRE(rig.app.workspace.change(setEffect(0, state)));
        test::deliverMessages();
        keepToLookAt(card, "tube-drive-alone-" + juce::String(name), 4.0f);
        for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
            page.setSize(size.x, size.y);
            keepToLookAt(page, "mixer-tube-drive-" + juce::String(name) + "-" + juce::String(size.x) + "x" +
                                   juce::String(size.y));
        }
        page.setSize(1280, 800);
    }
    REQUIRE(rig.app.workspace.change(setEffect(0, tape)));
    test::deliverMessages();
    keepToLookAt(page, "mixer-tube-drive-sharp-screen", 2.0f);
    keepToLookAt(card, "tube-drive-alone", 4.0f);
    keepToLookAt(test::find<mixer::EffectCard>(page, "FX 4"), "tube-drive-alone-off", 4.0f);
}

TEST_CASE("pictures of a tube drive while a song plays, at a kick and before the next one")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    Song song = songForLargeViews();
    song.tempo = Tempo{90};
    song.effects = {TubeDrive{.drive = TubeDriveAmount{80}}, Delay{}, Compressor{}, Gate{}};
    song.tracks[0].sends[0] = Volume{100};
    song.tracks[1].sends[0] = Volume{0};
    REQUIRE(rig.app.workspace.openSong(song).ok());
    page.setSize(1280, 800);
    openMixerAndShelf(page);
    rig.app.workspace.togglePlay();
    constexpr int picture = 2400;
    const auto playOn = [&](int pictures) {
        for (int each = 0; each < pictures; ++each) {
            rig.run(picture);
            test::letTimeGoBy(50);
        }
        rig.deliverChanges();
    };
    const auto keep = [&](const juce::String& moment) {
        for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
            page.setSize(size.x, size.y);
            keepToLookAt(page, "tube-drive-" + moment + "-" + juce::String(size.x) + "x" + juce::String(size.y));
        }
        auto& pedal = test::find<mixer::EffectCard>(page, "FX 1");
        keepToLookAt(pedal, "tube-drive-" + moment, 4.0f);
        return pedal.createComponentSnapshot({18, 20, 112, 36});
    };
    playOn(41); // A beat has 13.3 of these pictures, so the fourth kick was a moment ago.
    const auto loud = keep("at-a-kick");
    playOn(12);
    const auto quiet = keep("before-the-next");
    int differs = 0;
    for (int x = 0; x < loud.getWidth(); ++x)
        differs += loud.getPixelAt(x, 18) != quiet.getPixelAt(x, 18) ? 1 : 0;
    CHECK(differs > 20);
}

TEST_CASE("pictures of a delay while a song plays, when two echoes are heard and when none is")
{
    DelayThatPlays play{{.left = EchoSteps{4}, .right = EchoSteps{6}, .repeats = Repeats{70}}, "delay-"};
    const auto atRest = play.keep("at-rest");
    play.rig.app.workspace.togglePlay();
    play.playOn(64); // After 12 steps, one hears the third echo left and the second right.
    const auto loud = play.keep("loud");
    play.playOn(13); // The next one comes after 16 steps.
    const auto quiet = play.keep("quiet");
    CHECK(brightPixelsOf(atRest) > brightPixelsOf(loud));
    CHECK(brightPixelsOf(loud) > brightPixelsOf(quiet) + 10);
}

TEST_CASE("pictures of a delay with Ping-pong, Tape and Duck while a song plays, on the pedal and in the large view")
{
    DelayThatPlays play{{.left = EchoSteps{3},
                         .right = EchoSteps{5},
                         .repeats = Repeats{70},
                         .duck = DuckAmount{60},
                         .pingPong = true,
                         .tape = TapeAmount{40}},
                        "ping-pong-"};
    play.keep("at-rest");
    play.rig.app.workspace.togglePlay();
    play.playOn(44); // After 8 steps, one hears the first echo right.
    play.keep("right");
    play.playOn(15); // After 11 steps, the second one left.
    play.keep("left");
    test::find<juce::Button>(play.page, "Edit FX 1").onClick();
    test::letTimeGoBy(300);
    play.playOn(25); // After 16 steps, the second one right.
    play.keep("large");
}

TEST_CASE("pictures of a delay with parts of a step, on its pedal and in its large view")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    REQUIRE(rig.app.workspace.openSong(songToMix()).ok());
    openMixerAndShelf(page);
    struct Case {
        const char* name;
        EchoSteps left, right;
    };
    for (const auto& [name, left, right] :
         {Case{"half-and-two-thirds", {1, 2}, {2, 3}}, Case{"quickest", {1, 4}, {1, 3}},
          Case{"triplet-and-dotted", {4, 3}, {3, 2}}}) {
        REQUIRE(rig.app.workspace.change(setEffect(0, Delay{.left = left, .right = right, .repeats = Repeats{70}})));
        rig.deliverChanges();
        const juce::String beginning = "delay-" + juce::String{name} + "-";
        keepToLookAt(test::find<mixer::EffectCard>(page, "FX 1"), beginning + "pedal", 4.0f);
        for (const bool isLarge : {false, true}) {
            if (isLarge)
                test::find<juce::Button>(page, "Edit FX 1").onClick();
            for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
                page.setSize(size.x, size.y);
                test::deliverMessages();
                keepToLookAt(page, beginning + (isLarge ? "large-" : "page-") + juce::String(size.x) + "x" +
                                       juce::String(size.y));
            }
        }
        test::find<juce::TextButton>(page, "Back to all effects").onClick();
    }
}

TEST_CASE("pictures of the mixer with an amp in the rack and one on Master")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    REQUIRE(rig.app.workspace.openSong(songToMix()).ok());
    const Amp dirty{.gain = AmpGain{65},
                    .bass = AmpBass{55},
                    .mid = AmpMid{70},
                    .treble = AmpTreble{40},
                    .sweetSpot = AmpSweetSpot{900},
                    .box = Amp::Box::wall,
                    .mic = Amp::Mic::nearRim};
    Amp quiet = dirty;
    quiet.model = Amp::Model::americanTweed;
    quiet.volume = AmpVolume{-24}; // In half decibels.
    quiet.box = Amp::Box::smallBox;
    quiet.mic = Amp::Mic::farCenter;
    for (const auto& command :
         {setEffect(0, dirty), setEffect(1, Reverb{}),
          setEffect(2, Amp{.model = Amp::Model::acoustic, .isOn = false, .box = Amp::Box::open, .mic = Amp::Mic::farRim}),
          setSend(0, 0, Volume{100}), setSend(4, 0, Volume{60}), setMasterEffect(3, quiet)})
        REQUIRE(rig.app.workspace.change(command));
    openMixerAndShelf(page);
    page.setSize(1280, 800);
    test::deliverMessages();
    const auto keepAlone = [&page](const juce::String& place, const juce::String& name, float loudness) {
        auto& card = test::find<mixer::EffectCard>(page, place);
        card.showNeedle(loudness);
        keepToLookAt(card, name, 4.0f);
    };
    keepAlone("FX 1", "amp-alone", 0);
    keepAlone("FX 3", "amp-alone-off", mixer::ampDial.getStart());
    for (const auto& size : windowSizes) {
        page.setSize(size.x, size.y);
        keepToLookAt(page, "mixer-amp-" + juce::String(size.x) + "x" + juce::String(size.y));
    }
    page.setSize(1280, 800);
    keepToLookAt(page, "mixer-amp-sharp-screen", 2.0f);
    const auto keepShown = [&page](const juce::String& link, const juce::String& name) {
        for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
            page.setSize(size.x, size.y);
            test::find<juce::Button>(page, link).onClick();
            test::letTimeGoBy(1000);
            keepToLookAt(page, "mixer-amp-" + name + "-" + juce::String(size.x) + "x" + juce::String(size.y));
        }
    };
    keepShown("Show FX 3 Grand Touring (Amp), off", "off");
    keepShown("Show Master 4 Grand Touring (Amp)", "on-master"); // Until then, the effects of Master have no size.
    keepAlone("Master 4", "amp-on-master", -27); // About in the middle of its dial.
    REQUIRE(rig.app.workspace.change(setMasterEffect(3, Amp{.model = Amp::Model::tinyRadio, .isOn = false})));
    test::deliverMessages();
    keepShown("Show Master 4 Grand Touring (Amp), off", "off-on-master");

    test::HiddenWindow window{page};
    auto& lever = test::find<mixer::FootSwitch>(page, "Master 4 on");
    window.pressAt(lever, {12, 33}, 1000);
    window.dragTo(lever, {12, 21}, 1010); // Not quite to the middle.
    keepToLookAt(page, "mixer-amp-lever-in-hand-1280x800");
    keepToLookAt(test::find<mixer::EffectCard>(page, "Master 4"), "amp-lever-in-hand", 4.0f);
    window.releaseAt(lever, {12, 21}, 1020);

    // Armed note on FX 1 Amp Model, Sweet spot, Box and Mic: purple outlines must stay clear of all labels and bezels.
    rig.app.workspace.showSide(PatternSide::automation);
    rig.app.workspace.putAutomationNote({0, 0});
    REQUIRE(rig.app.workspace.change(setAutomationNote(
        rig.app.workspace.shownPlace(), {0, 0},
        {.changes = {{"effect.1.amp.model", std::string("bass")},
                     {"effect.1.amp.sweet_spot", 1200.0},
                     {"effect.1.amp.box", std::string("direct")},
                     {"effect.1.amp.mic", std::string("far_center")}}})));
    rig.app.workspace.setArmed(true);
    test::deliverMessages();
    test::find<juce::Button>(page, "Show FX 1 Grand Touring (Amp)").onClick();
    test::letTimeGoBy(1000);
    keepToLookAt(test::find<mixer::EffectCard>(page, "FX 1"), "amp-armed-sweet-spot", 4.0f);
}

TEST_CASE("pictures of a reverb while a song plays, before Freeze and with it")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    Song song = songForLargeViews();
    song.effects = {Delay{}, Reverb{.length = ReverbLength{2600}, .duck = DuckAmount{40}, .shimmer = ShimmerAmount{30}},
                    Compressor{}, TubeDrive{}};
    song.tracks[0].sends[1] = Volume{100};
    song.tracks[1].sends[1] = Volume{60};
    REQUIRE(rig.app.workspace.openSong(song).ok());
    page.setSize(1280, 800);
    openMixerAndShelf(page);
    const auto playOn = [&] {
        for (int picture = 0; picture < 20; ++picture) {
            rig.run(2400);
            test::letTimeGoBy(50);
        }
        rig.deliverChanges();
    };
    const auto keep = [&](const juce::String& moment) {
        for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
            page.setSize(size.x, size.y);
            const auto name = "ocean-" + moment + "-" + juce::String(size.x) + "x" + juce::String(size.y);
            keepToLookAt(page, name);
            keepToLookAt(page, name + "-sharp", 2.0f);
        }
        keepToLookAt(test::find<mixer::EffectCard>(page, "FX 2"), "ocean-" + moment, 4.0f);
    };
    keep("at-rest");
    rig.app.workspace.togglePlay();
    playOn();
    keep("playing");
    auto& freeze = test::find<juce::Button>(page, "FX 2 Reverb Freeze");
    freeze.onClick();
    playOn();
    CHECK(freeze.getToggleState());
    keep("frozen");
    freeze.onClick();
    test::find<juce::Button>(page, "Edit FX 2").onClick(); // Its picture begins with the sound that it sees.
    playOn();
    keep("large-view");
    freeze.onClick();
    playOn();
    keep("large-view-frozen");
    freeze.onClick();
    playOn();
    CHECK_FALSE(freeze.getToggleState());
    keep("large-view-after-freeze");
}

TEST_CASE("pictures of the places of effects in all columns, with effects that are on and off")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    REQUIRE(rig.app.workspace.openSong(songToMix()).ok());
    const int last = firstPlaceOf(Rack::group4) + 3; // It has the longest name.
    for (const auto& command :
         {setEffect(0, Tremolo{.isOn = false}), setEffect(1, Compressor{}), setEffect(2, Reverb{}),
          setEffect(3, Tremolo{}), setEffectAt(firstPlaceOf(Rack::group1), Compressor{}),
          setEffectAt(firstPlaceOf(Rack::group2), TrackFilter{}),
          setEffectAt(firstPlaceOf(Rack::group2) + 1, Tremolo{}),
          setEffectAt(firstPlaceOf(Rack::group2) + 2, Pumper{.isOn = false}), setEffectAt(last, Eq{}),
          setMasterEffect(0, Eq{}), setMasterEffect(1, Tremolo{}), setMasterEffect(2, TubeDrive{.isOn = false})})
        REQUIRE(rig.app.workspace.change(command));
    openMixerAndShelf(page);
    test::find<juce::Button>(page, "FX 1-8 rack").onClick();
    const auto keep = [&](const juce::String& name) {
        test::letTimeGoBy(300);
        for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
            page.setSize(size.x, size.y);
            const auto picture = "places-" + name + "-" + juce::String(size.x) + "x" + juce::String(size.y);
            keepToLookAt(page, picture);
            keepToLookAt(page, picture + "-sharp", 2.0f);
        }
    };
    keep("open");
    test::find<juce::Button>(page, "Edit Tracks 13-16 FX 4").onClick();
    test::find<juce::Button>(page, "FX 1-8 rack").onClick();
    keep("beside-a-large-view");
    test::find<juce::Button>(page, "Back to all effects").onClick();
    test::find<juce::Button>(page, "Master rack").onClick();
    keep("beside-master");
    const test::SkinForATest usualAfterwards{{}};
    look::changeSkin(look::readyMadeSkin("Daylight")->skin, page);
    keep("in-daylight");
}

TEST_CASE("a picture of the mixer while a delay is dragged")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    page.setSize(1280, 800);
    test::HiddenWindow window{page};
    REQUIRE(rig.app.workspace.openSong(songToMix()).ok());
    constexpr int ofLast = firstPlaceOf(Rack::group4);
    for (const auto& command :
         {setEffect(1, Reverb{}), setEffect(2, Compressor{}), setEffectAt(ofLast, Eq{}),
          setEffectAt(ofLast + 1, Delay{.isOn = false}), setEffectAt(ofLast + 2, Maximizer{}),
          setMasterEffect(3, Eq{})})
        REQUIRE(rig.app.workspace.change(command));
    openMixerAndShelf(page);
    test::deliverMessages();
    const auto& from = test::find<juce::Button>(page, "Show Tracks 13-16 FX 2 Lily Echo (Delay), off");
    test::find<juce::Button>(page, "Show Tracks 13-16 FX 2 Lily Echo (Delay), off").onClick();
    test::letTimeGoBy(300);
    const auto time = juce::Time::currentTimeMillis();
    window.press(from, time);
    window.dragTo(from, from.getLocalBounds().getCentre().translated(0, 14).toFloat(), time + 20);
    const auto dragOnto = [&](const juce::Component& to, const juce::String& name) {
        window.dragTo(to, to.getLocalBounds().getCentre().toFloat(), time + 40);
        test::deliverMessages();
        keepToLookAt(page, name);
    };
    SUBCASE("above a fader")
    {
        dragOnto(test::find<juce::Button>(page, "Add an effect to Tracks 5-8 FX 2"), "mixer-drag-1280x800");
    }
    SUBCASE("on the shelf")
    {
        dragOnto(test::find<mixer::EffectCard>(page, "Tracks 13-16 FX 1"), "mixer-drag-on-shelf-1280x800");
    }
    window.release(from, time + 60);
}

TEST_CASE("pictures of the mixer with a fuzz beside other effects")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    REQUIRE(rig.app.workspace.openSong(songToMix()).ok());
    const Fuzz lit{.drive = FuzzDrive{100},
                   .fuzz = FuzzAmount{100},
                   .tone = FuzzTone{100},
                   .volume = FuzzVolume{0},
                   .octave = FuzzOctave{100},
                   .starve = FuzzStarve{100}};
    const Fuzz switchedOff{.drive = FuzzDrive{80},
                           .fuzz = FuzzAmount{60},
                           .tone = FuzzTone{70},
                           .volume = FuzzVolume{-6},
                           .isOn = false,
                           .octave = FuzzOctave{80},
                           .starve = FuzzStarve{75}};
    for (const auto& command : {setEffect(0, lit), setEffect(1, TubeDrive{}), setEffect(2, switchedOff),
                                setSend(0, 0, Volume{100}), setSend(4, 1, Volume{35})})
        REQUIRE(rig.app.workspace.change(command));
    openMixerAndShelf(page);
    for (const auto& size : windowSizes) {
        page.setSize(size.x, size.y);
        keepToLookAt(page, "mixer-fuzz-" + juce::String(size.x) + "x" + juce::String(size.y));
    }
    page.setSize(1280, 800);
    keepToLookAt(page, "mixer-fuzz-sharp-screen", 2.0f);
    const Fuzz dark{.drive = FuzzDrive{100},
                    .fuzz = FuzzAmount{0},
                    .tone = FuzzTone{100},
                    .volume = FuzzVolume{FuzzVolume::lowest},
                    .isOn = false,
                    .octave = FuzzOctave{80},
                    .starve = FuzzStarve{75}};
    for (const auto& [name, fuzz] : {std::pair{"fuzz-alone", lit}, std::pair{"fuzz-alone-off", dark}}) {
        REQUIRE(rig.app.workspace.change(setMasterEffect(3, fuzz)));
        test::letTimeGoBy(50);
        keepToLookAt(test::find<mixer::EffectCard>(page, "Master 4"), name, 4.0f);
    }
}

TEST_CASE("pictures of the pedal of the crusher, with little and with much crushing, alone and on the page")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    REQUIRE(rig.app.workspace.openSong(songToMix()).ok());
    const Crusher little{
        .bits = CrusherBits{12}, .rate = CrusherRate{24000}, .tone = CrusherTone{100}, .cleanBass = CrusherBass{120}};
    const Crusher much{
        .bits = CrusherBits{1}, .rate = CrusherRate{1500}, .jitter = CrusherJitter{60}, .volume = CrusherVolume{-9}};
    const Crusher none{.bits = CrusherBits{16}, .rate = CrusherRate{48000}};
    for (const auto& command :
         {setEffect(0, Crusher{}), setEffect(1, Reverb{}), setSend(0, 0, Volume{100}), setSend(4, 0, Volume{60})})
        REQUIRE(rig.app.workspace.change(command));
    openMixerAndShelf(page);
    page.setSize(1280, 800);
    test::deliverMessages();
    auto& card = test::find<mixer::EffectCard>(page, "FX 1");
    auto off = much;
    off.isOn = false;
    for (const auto& [name, crusher] :
         {std::pair{"as-new", Crusher{}}, {"none", none}, {"little", little}, {"much", much}, {"off", off}}) {
        REQUIRE(rig.app.workspace.change(setEffect(0, crusher)));
        test::deliverMessages();
        keepToLookAt(card, "crusher-alone-" + juce::String(name), 4.0f);
        for (const auto& size : windowSizes) {
            page.setSize(size.x, size.y);
            keepToLookAt(page,
                         "crusher-" + juce::String(name) + "-" + juce::String(size.x) + "x" + juce::String(size.y));
        }
        page.setSize(1280, 800);
    }
    REQUIRE(rig.app.workspace.change(setEffect(0, little)));
    test::deliverMessages();
    keepToLookAt(page, "crusher-sharp-screen", 2.0f);
    keepToLookAt(page, "crusher-screen-at-125", 1.25f);
    REQUIRE(rig.app.workspace.change(setMasterEffect(3, Crusher{})));
    test::deliverMessages();
    test::find<juce::Button>(page, "Show Master 4 8-Bit Hero (Crusher)").onClick();
    test::letTimeGoBy(300); // Until then, the effects of Master have no size.
    keepToLookAt(test::find<mixer::EffectCard>(page, "Master 4"), "crusher-alone-on-master", 4.0f);
}

TEST_CASE("pictures of overlapping Wizard shots on the rail and at the bumpers")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    Song song = songToMix();
    song.effects[0] = Distortion{.magic = DistortionMagic{85}, .ball = Distortion::Ball::shoot,
        .sync = false, .speed = DistortionSpeed{2}};
    song.tracks[0].sends[0] = Volume{100};
    song.tracks[0].volume = Volume{100};
    song.patterns[0].at({0, 1}) = Note{.velocity = Velocity{70}};
    song.patterns[0].at({0, 2}) = Note{.velocity = Velocity{35}};
    REQUIRE(rig.app.workspace.openSong(song).ok());
    page.setSize(1280, 800);
    openMixerAndShelf(page);
    auto& panel = partOf<MixerPanel>(page);
    auto now = LiveEngine::Clock::now();
    panel.clock = [&now] { return now; };
    panel.showsLessMovement = [] { return false; };
    test::letTimeGoBy(60);
    rig.app.workspace.togglePlay();
    std::array<float, 2400> left{}, right{};
    for (int frame = 1; frame <= 15; ++frame) {
        rig.app.engine.process(left.data(), right.data(), 2400, now);
        rig.model.refreshHeardPlayhead();
        now += std::chrono::milliseconds{50};
        test::letTimeGoBy(60);
        rig.deliverChanges();
        for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
            page.setSize(size.x, size.y);
            keepToLookAt(page, "wizard-flight-" + juce::String(frame) + "-" + juce::String(size.x)
                + "x" + juce::String(size.y));
        }
    }
    const auto seen = rig.app.engine.bumperHitsNow()[0];
    CHECK(seen.hits == BumperCounts{1, 1, 1});
}

TEST_CASE("pictures of the pedal of the distortion, on and off, Roll and Shoot with lit bumper, alone and on the page")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    REQUIRE(rig.app.workspace.openSong(songToMix()).ok());
    const Distortion roll{.gain = DistortionGain{60},
                          .bass = DistortionBass{50},
                          .treble = DistortionTreble{55},
                          .scoop = DistortionScoop{20},
                          .sweetSpot = DistortionSweetSpot{1200},
                          .magic = DistortionMagic{35},
                          .ball = Distortion::Ball::roll,
                          .sync = true,
                          .steps = DistortionSteps{4}};
    Distortion shoot = roll;
    shoot.ball = Distortion::Ball::shoot;
    Distortion off = shoot;
    off.isOn = false;
    for (const auto& command :
         {setEffect(0, roll), setEffect(1, Reverb{}), setSend(0, 0, Volume{100}), setSend(4, 0, Volume{60})})
        REQUIRE(rig.app.workspace.change(command));
    openMixerAndShelf(page);
    page.setSize(1280, 800);
    test::deliverMessages();
    auto& card = test::find<mixer::EffectCard>(page, "FX 1");
    for (const auto& [name, state, bumpers] :
         std::vector<std::tuple<const char*, Distortion, mixer::BumperGlow>>{
             {"roll", roll, {0.0f, 0.0f, 0.0f}},
             {"shoot-lit", shoot, {1.0f, 0.0f, 0.0f}},
             {"off", off, {0.0f, 0.0f, 0.0f}},
         }) {
        REQUIRE(rig.app.workspace.change(setEffect(0, state)));
        test::deliverMessages();
        card.showBumpers(bumpers);
        keepToLookAt(card, "wizard-alone-" + juce::String(name), 4.0f);
        for (const auto& size : windowSizes) {
            page.setSize(size.x, size.y);
            card.showBumpers(bumpers);
            keepToLookAt(page,
                         "wizard-" + juce::String(name) + "-" + juce::String(size.x) + "x" + juce::String(size.y));
        }
        page.setSize(1280, 800);
    }
    REQUIRE(rig.app.workspace.change(setMasterEffect(3, shoot)));
    test::deliverMessages();
    test::find<juce::Button>(page, "Show Master 4 The Wizard (Distortion)").onClick();
    test::letTimeGoBy(300);
    auto& masterCard = test::find<mixer::EffectCard>(page, "Master 4");
    masterCard.showBumpers({0.0f, 1.0f, 0.0f});
    keepToLookAt(masterCard, "wizard-alone-on-master", 4.0f);
}

TEST_CASE("the faint 0% beside an effect that no track uses can be read in every skin, and is paler than an amount")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    for (const auto& command : {setEffect(1, Reverb{}), setEffect(2, TrackFilter{}), switchEffect(2, false),
                                setEffect(3, Compressor{}), setSend(5, 0, Volume{40})})
        REQUIRE(rig.app.workspace.change(command));
    openMixerAndShelf(page);
    test::deliverMessages();
    const auto strongestIn = [&page](const juce::String& name, float scale) {
        const auto& box = test::find<mixer::SliderBox>(page, name);
        const auto besideEdge = box.getLocalBounds().withTrimmedLeft(box.getWidth() / 2).reduced(4);
        return strongestContrast(drawn(page, box, besideEdge, scale), look::colour::page);
    };
    const test::SkinForATest usualAfterwards{{}};
    for (const auto& [name, skin] : look::readyMadeSkins()) {
        CAPTURE(name);
        look::changeSkin(skin, page);
        for (const auto& size : windowSizes) {
            CAPTURE(size.x);
            page.setSize(size.x, size.y);
            const auto faint = strongestIn("Track 4 send to FX 2", untilStrokesFillPixels);
            CHECK(faint >= canBeRead);
            CHECK(faint < 0.7 * strongestIn("Track 6 send to FX 1", untilStrokesFillPixels));
            CHECK(strongestIn("Track 4 send to FX 2", 1) >= isLeftOfFaintStroke);
            keepToLookAt(page, "faint-zero-" + name + "-" + juce::String(size.x) + "x" + juce::String(size.y));
        }
    }
}

TEST_CASE("pictures of the mixer with a gate beside other effects")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    REQUIRE(rig.app.workspace.openSong(songToMix()).ok());
    const Gate slow{GateThreshold{-30}, GateAttack{5}, GateHold{120}, GateRelease{700}};
    for (const auto& command :
         {setEffect(0, slow), setEffect(1, Gate{.isOn = false}), setEffect(2, Compressor{}), setEffect(3, Delay{}),
          setEffect(4, Reverb{}), setSend(0, 0, Volume{100}), setSend(4, 0, Volume{60}), setSend(4, 3, Volume{35})})
        REQUIRE(rig.app.workspace.change(command));
    openMixerAndShelf(page);
    auto& threshold = test::find<juce::Slider>(page, "FX 1 Gate Threshold");
    CHECK(layout::areaBounds().largePanel.contains(page.getLocalArea(&threshold, threshold.getLocalBounds())));
    for (const auto& size : windowSizes) {
        page.setSize(size.x, size.y);
        keepToLookAt(page, "mixer-gate-" + juce::String(size.x) + "x" + juce::String(size.y));
    }
    page.setSize(1280, 800);
    auto& pedal = test::find<mixer::EffectCard>(page, "FX 1");
    keepToLookAt(pedal, "gate-alone-shut", 4.0f);
    pedal.showOpening(0.5f);
    keepToLookAt(pedal, "gate-alone-half-open", 4.0f);
    keepToLookAt(test::find<mixer::EffectCard>(page, "FX 2"), "gate-alone-off", 4.0f);
    keepToLookAt(page, "mixer-gate-sharp-screen", 2.0f);
    pedal.showOpening(0);
    const auto keepOnPage = [&](const juce::String& name, const Gate& gate) {
        REQUIRE(rig.app.workspace.change(setEffect(0, gate)));
        test::letTimeGoBy(50);
        for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
            page.setSize(size.x, size.y);
            keepToLookAt(page, name + "-on-page-" + juce::String(size.x) + "x" + juce::String(size.y));
            keepToLookAt(page, name + "-on-page-" + juce::String(size.x) + "x" + juce::String(size.y) + "-sharp", 2.0f);
        }
        keepToLookAt(pedal, name, 4.0f);
        keepToLookAt(pedal, name + "-in-its-own-size");
    };
    keepOnPage("gate-usual", Gate{});
    keepOnPage("gate-off", Gate{.isOn = false});
    keepOnPage("gate-with-range", Gate{.range = GateRange{12}, .sidechain = Sidechain{16}});
    keepOnPage("gate-with-least-range", Gate{.range = GateRange{60}, .sidechain = Sidechain{2}});
    pedal.showOpening(0.08f);
    keepToLookAt(pedal, "gate-with-letters", 4.0f);
    // The reverb is out of view until then.
    test::find<juce::Button>(page, "Show FX 5 Deep Ocean (Reverb)").onClick();
    test::letTimeGoBy(300);
    keepToLookAt(page, "mixer-gate-beside-a-reverb-1280x800");
}

TEST_CASE("pictures of the effects of Master, in its strip and on the shelf")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    REQUIRE(rig.app.workspace.openSong(songForLargeViews()).ok());
    for (const auto& command :
         {setMasterEffect(0, Eq{}), setMasterEffect(1, Compressor{.threshold = CompressorThreshold{-20}}),
          setMasterEffect(2, Reverb{}), switchMasterEffect(2, false)})
        REQUIRE(rig.app.workspace.change(command));
    openMixerAndShelf(page);
    test::letTimeGoBy(50);
    const auto keepBoth = [&](const juce::String& name) {
        for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
            page.setSize(size.x, size.y);
            const auto picture = "master-" + name + "-" + juce::String(size.x) + "x" + juce::String(size.y);
            keepToLookAt(page, picture);
            keepToLookAt(page, picture + "-sharp", 2.0f);
        }
    };
    keepBoth("effects");
    test::find<juce::Button>(page, "Show Master 1 Voodoo FX 3000 (EQ)").onClick();
    test::letTimeGoBy(1000);
    rig.app.workspace.togglePlay();
    const auto playSixSteps = [&rig] { // A large view hears the song only from the moment that it opens.
        for (int step = 0; step < 6; ++step) {
            rig.run(test::Rig::framesPerStep);
            test::letTimeGoBy(50);
        }
    };
    playSixSteps();
    keepBoth("pedals");
    test::find<juce::Button>(page, "Edit Master 1").onClick();
    playSixSteps();
    keepBoth("eq-large");
    test::find<juce::Button>(page, "Back to all effects").onClick();
    test::find<juce::Button>(page, "Edit Master 2").onClick();
    playSixSteps();
    keepBoth("compressor-large");
    test::find<juce::Button>(page, "Edit Master 2").onClick();
    page.setSize(1280, 800);
    for (const auto& kind : mixer::effectKinds()) {
        REQUIRE(rig.app.workspace.change(setMasterEffect(3, kind.usual))); // With the widest number.
        test::letTimeGoBy(50);
        keepToLookAt(test::find<mixer::EffectCard>(page, "Master 4"), "master-pedal-" + juce::String(kind.name), 3.0f);
    }
}

TEST_CASE("pictures of the effects of four tracks, above their faders and on the shelf")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    REQUIRE(rig.app.workspace.openSong(songForLargeViews()).ok());
    const int first = firstPlaceOf(Rack::group4); // They have the longest names.
    for (const auto& command :
         {setEffectAt(firstPlaceOf(Rack::group1), Compressor{}), setEffectAt(firstPlaceOf(Rack::group1) + 1, Eq{}),
          setEffectAt(first, Eq{}), setEffectAt(first + 1, Delay{}), setEffectAt(first + 2, Maximizer{}),
          switchEffectAt(first + 1, false), setMasterEffect(3, Maximizer{})})
        REQUIRE(rig.app.workspace.change(command));
    openMixerAndShelf(page);
    const auto keep = [&](const juce::String& name) {
        test::letTimeGoBy(300);
        for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
            page.setSize(size.x, size.y);
            const auto picture = "four-tracks-" + name + "-" + juce::String(size.x) + "x" + juce::String(size.y);
            keepToLookAt(page, picture);
            keepToLookAt(page, picture + "-sharp", 2.0f);
        }
    };
    keep("beside-fx-1-8");
    test::find<juce::Button>(page, "Tracks 13-16 rack").onClick();
    keep("effects");
    auto& nameOfStrip = test::find<juce::Button>(page, "Show Tracks 1-4 rack");
    nameOfStrip.onClick();
    nameOfStrip.setState(juce::Button::buttonOver);
    keep("name-under-the-mouse");
    nameOfStrip.setState(juce::Button::buttonNormal);
    test::find<juce::Button>(page, "Tracks 13-16 rack").onClick();
    test::find<juce::Button>(page, "Edit Tracks 13-16 FX 1").onClick();
    keep("eq-large");
    test::find<juce::Button>(page, "Back to all effects").onClick();
    for (const juce::String name : {"Tracks 1-4 solo", "Tracks 5-8 mute"})
        test::find<juce::TextButton>(page, name).onClick();
    test::deliverMessages();
    keep("mute-and-solo");
    const test::SkinForATest usualAfterwards{{}};
    auto skins = look::readyMadeSkins();
    look::OwnSkin own{.name = "Own light one", .madeFrom = "RibBit"};
    own.background = juce::Colour{0xffd9e4d4};
    own.panels = juce::Colour{0xffeef6ea};
    own.buttons = juce::Colour{0xffcfe0c8};
    own.words = juce::Colour{0xff16240f};
    skins.push_back({own.name, look::skinOf(own)});
    own = {.name = "Own dark one", .madeFrom = "Lavender", .panels = juce::Colour{0xff3a1210}};
    skins.push_back({own.name, look::skinOf(own)});
    for (const auto& [name, skin] : skins) {
        look::changeSkin(skin, page);
        keepToLookAt(page, "four-tracks-" + name + "-1280x800-sharp", 2.0f);
    }
}

TEST_CASE("pictures of both names of an effect, in the list, in a tooltip and in the row")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    page.setLookAndFeel(&look.look); // Also while a list is open inside.
    REQUIRE(rig.app.workspace.openSong(songForLargeViews()).ok());
    const int last = firstPlaceOf(Rack::group4) + 3;
    REQUIRE(rig.app.workspace.change(setEffectAt(last, Pumper{}))); // It has the longest name.
    openMixerAndShelf(page);
    test::find<juce::Button>(page, "Tracks 13-16 rack").onClick();
    test::letTimeGoBy(300);
    const std::array sizes{juce::Point{960, 600}, juce::Point{1280, 800}};
    const auto keep = [&page](const juce::String& name) {
        const auto size = juce::String(page.getWidth()) + "x" + juce::String(page.getHeight());
        keepToLookAt(page, "both-names-" + name + "-" + size + "-sharp", 2.0f);
    };
    const auto above = [&page]() -> juce::Button& {
        return test::find<juce::Button>(page, "Show Tracks 13-16 FX 4 Dolphin Jumper (Pumper)");
    };
    const auto showIt = [&above] {
        above().onClick();
        test::letTimeGoBy(300);
    };
    for (const auto& size : sizes) {
        page.setSize(size.x, size.y);
        showIt();
        auto& scaled = *page.getChildComponent(1); // It has the size of the page, whatever that of the window is.
        juce::TooltipWindow tooltips{&scaled};
        tooltips.displayTip(above().localPointToGlobal(above().getLocalBounds().getCentre()), above().getTooltip());
        keep("tooltip");
        auto& send = test::find<mixer::SliderBox>(page, "Track 1 send to FX 4");
        tooltips.displayTip(send.localPointToGlobal(send.getLocalBounds().getCentre()), send.getTooltip());
        keep("tooltip-of-send");
        tooltips.hideTip();
        test::ListsInside lists{scaled};
        test::find<juce::Button>(page, "Add an effect to Tracks 13-16 FX 2").onClick();
        CHECK(lists.has("Dolphin Jumper (Pumper)")); // Without waiting, or JUCE closes the list of a test.
        keep("list");
        juce::PopupMenu::dismissAllActiveMenus();
        test::letTimeGoBy(300);
    }
    showIt();
    for (const auto& [button, name] : {std::pair{"Preset: On every beat", "presets"}, {"Save preset as", "line"}}) {
        test::find<juce::Button>(page, button).onClick();
        for (const auto& size : sizes) {
            page.setSize(size.x, size.y);
            keep(name);
        }
    }
    page.setLookAndFeel(nullptr);
}

TEST_CASE("pictures of the row that says where an effect goes, beside the longest names, and of the list for it")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    page.setLookAndFeel(&look.look); // Also while a list is open inside.
    REQUIRE(rig.app.workspace.openSong(songForLargeViews()).ok());
    const int last = firstPlaceOf(Rack::group4) + 3;
    for (const auto& command : {setEffectAt(last, Pumper{}), setEffectAt(6, Reverb{}), setEffectGoal(6, ToEffect{1})})
        REQUIRE(rig.app.workspace.change(command)); // The Pumper has the longest name of all effects.
    openMixerAndShelf(page);
    auto& bar = partOf<mixer::EffectBar>(page);
    const std::array sizes{juce::Point{960, 600}, juce::Point{1280, 800}};
    const auto keep = [&](const juce::String& name) {
        const auto size = juce::String(page.getWidth()) + "x" + juce::String(page.getHeight());
        const auto picture = "goal-" + name + "-" + size;
        keepToLookAt(page, picture + "-sharp", 2.0f);
        keepToLookAt(bar, picture + "-row", 2.0f);
    };
    const auto keepInBothSizes = [&](const juce::String& name) {
        test::letTimeGoBy(300);
        for (const auto& size : sizes) {
            page.setSize(size.x, size.y);
            keep(name);
        }
    };
    test::find<juce::Button>(page, "Next effect").onClick();
    keepInBothSizes("reverb");
    const auto& defaults = mixer::defaultPresetsFor(Reverb{});
    const auto longest = std::ranges::find(defaults, "Thin and bright", &mixer::EffectPreset::name);
    REQUIRE(longest != defaults.end());
    auto& own = rig.app.ownEffects.of(Reverb{});
    const auto choose = [&](const juce::String& name, Identity preset) {
        REQUIRE(rig.app.workspace.change(chooseEffectPreset(1, longest->settings, preset)));
        keepInBothSizes(name);
        REQUIRE(rig.app.workspace.change(chooseEffectPreset(1, Reverb{.volume = Volume{33}}, preset)));
        keepInBothSizes(name + "-changed");
    };
    choose("Thin and bright", std::get<Identity>(longest->id));
    for (const std::string name :
         {"My favourite chorus lead", "Countermelodies", "Electroencephalographically", // One word goes into one line.
          "Electroacoustically", "Long tail for the last chorus and ending"}) {         // No name can be longer.
        REQUIRE(own.save({{name, longest->settings}}));
        const auto saved = std::ranges::find(own.all(), name, [](const auto& each) { return each.sound.name; });
        choose(name, rig.app.ownEffects.pick(saved->number, longest->settings));
    }
    for (const auto& [name, goal] : {std::pair<juce::String, EffectGoal>{"to-master", ToMaster{}},
                                     {"to-four-tracks", ToGroup{3}},
                                     {"into-another", ToEffect{0}}}) {
        REQUIRE(rig.app.workspace.change(setEffectGoal(1, goal)));
        for (const auto& size : sizes) {
            test::letTimeGoBy(300);
            page.setSize(size.x, size.y);
            auto& scaled = *page.getChildComponent(1); // It has the size of the page, whatever that of the window is.
            juce::TooltipWindow tooltips{&scaled};
            auto& button = bar.goalButton();
            tooltips.displayTip(button.localPointToGlobal(button.getLocalBounds().getCentre()), button.getTooltip());
            keep(name + "-tooltip");
            tooltips.hideTip();
            test::ListsInside lists{scaled};
            button.onClick();
            CHECK(lists.has("Insert")); // Without waiting, or JUCE closes the list of a test.
            keep(name + "-list");
            juce::PopupMenu::dismissAllActiveMenus();
        }
    }
    test::find<juce::Button>(page, "Next effect").onClick();
    keepInBothSizes("compressor");
    {
        test::ListsInside lists{*page.getChildComponent(1)};
        bar.goalButton().onClick();
        CHECK(lists.has("Insert"));
        keep("compressor-list");
        juce::PopupMenu::dismissAllActiveMenus();
    }
    test::find<juce::Button>(page, "Tracks 13-16 rack").onClick();
    test::find<juce::Button>(page, "Show Tracks 13-16 FX 4 Dolphin Jumper (Pumper)").onClick();
    keepInBothSizes("pumper-of-four-tracks");
    page.setLookAndFeel(nullptr);
}

TEST_CASE("pictures of the pedal of the maximizer, alone and on the page")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    REQUIRE(rig.app.workspace.openSong(songForLargeViews()).ok());
    const auto put = [&](int place, const Effect& effect) {
        REQUIRE(rig.app.workspace.change(setMasterEffect(place, effect)));
    };
    put(0, Maximizer{});
    put(1, Reverb{});
    openMixerAndShelf(page);
    page.setSize(1280, 800);
    test::find<juce::Button>(page, "Show Master 1 Chick (Maximizer)").onClick();
    test::letTimeGoBy(1000);
    const auto pedal = [&](const juce::String& place) -> mixer::EffectCard& {
        return test::find<mixer::EffectCard>(page, place);
    };
    for (const int decibels : {6, 0, 15, 24}) {
        pedal("Master 1").showHeldBack(static_cast<float>(decibels));
        pedal("Master 1").showLufs(decibels == 0 ? lufsSilent : -14.2f);
        keepToLookAt(pedal("Master 1"), "maximizer-alone-" + juce::String(decibels), 4.0f);
    }
    pedal("Master 1").showHeldBack(6);
    pedal("Master 1").showLufs(-14.2f);
    for (const auto& size : windowSizes) {
        page.setSize(size.x, size.y);
        keepToLookAt(page, "mixer-maximizer-" + juce::String(size.x) + "x" + juce::String(size.y));
    }
    page.setSize(1280, 800);
    keepToLookAt(page, "mixer-maximizer-sharp-screen", 2.0f);

    test::find<juce::Button>(page, "Master 1 Compare").onClick();
    test::deliverMessages();
    keepToLookAt(pedal("Master 1"), "maximizer-alone-compare", 4.0f);
    for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
        page.setSize(size.x, size.y);
        keepToLookAt(page, "mixer-maximizer-compare-" + juce::String(size.x) + "x" + juce::String(size.y));
    }
    test::find<juce::Button>(page, "Master 1 Compare").onClick();
    test::deliverMessages();

    page.setSize(1280, 800);
    put(3, Maximizer{MaximizerLoudness{MaximizerLoudness::highest}, MaximizerCeiling{MaximizerCeiling::lowest},
                     MaximizerRelease{MaximizerRelease::highest}, false});
    test::letTimeGoBy(50);
    keepToLookAt(pedal("Master 4"), "maximizer-alone-off", 4.0f);
}

TEST_CASE("pictures of a bass that ducks with each kick, on the pedal and in the large view")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    REQUIRE(rig.app.workspace.openSong(songForLargeViews()).ok());
    const Compressor ducking{.threshold = CompressorThreshold{-24}, .sidechain = CompressorSidechain{1}};
    for (const auto& command : {setEffect(2, NoEffect{}), setEffect(3, ducking), setSend(0, 3, Volume{0})})
        REQUIRE(rig.app.workspace.change(command));
    openMixerAndShelf(page);
    test::find<juce::Button>(page, "Show FX 4 Shark Bite (Compressor)").onClick();
    test::letTimeGoBy(300);
    const auto keepSizes = [&](const juce::String& name) {
        for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
            page.setSize(size.x, size.y);
            keepToLookAt(page, name + "-" + juce::String(size.x) + "x" + juce::String(size.y));
            keepToLookAt(page, name + "-" + juce::String(size.x) + "x" + juce::String(size.y) + "-sharp", 2.0f);
        }
    };
    keepSizes("sidechain-pedal");
    test::find<juce::Button>(page, "Edit FX 4").onClick();
    rig.app.workspace.togglePlay();
    for (int step = 0; step < 44; ++step) {
        rig.run(test::Rig::framesPerStep);
        if (step % 4 == 3)
            test::letTimeGoBy(60);
    }
    keepSizes("sidechain-large");
}

TEST_CASE("pictures of Shark Bite (Compressor) with Bass cut and Auto Gain off and on, pedal and large view")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    REQUIRE(rig.app.workspace.openSong(songForLargeViews()).ok());
    const auto setup = [&](bool autoGainOn) {
        const Compressor comp{.threshold = CompressorThreshold{-24},
                              .ratio = CompressorRatio{8},
                              .mix = CompressorMix{60},
                              .sidechain = CompressorSidechain{1},
                              .bassCut = CompressorBassCut{120},
                              .autoGain = autoGainOn};
        for (const auto& command : {setEffect(2, NoEffect{}), setEffect(3, comp)})
            REQUIRE(rig.app.workspace.change(command));
        rig.deliverChanges();
    };
    setup(false);
    openMixerAndShelf(page);
    test::find<juce::Button>(page, "Show FX 4 Shark Bite (Compressor)").onClick();
    test::letTimeGoBy(300);
    const auto keepSizes = [&](const juce::String& name) {
        for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
            page.setSize(size.x, size.y);
            keepToLookAt(page, name + "-" + juce::String(size.x) + "x" + juce::String(size.y));
        }
    };
    keepToLookAt(test::find<mixer::EffectCard>(page, "FX 4"), "shark-bite-pedal-auto-off", 4.0f);
    keepSizes("shark-bite-pedal-auto-off");
    setup(true);
    keepToLookAt(test::find<mixer::EffectCard>(page, "FX 4"), "shark-bite-pedal-auto-on", 4.0f);
    keepSizes("shark-bite-pedal-auto-on");

    test::find<juce::Button>(page, "Edit FX 4").onClick();
    rig.app.workspace.togglePlay();
    for (int step = 0; step < 44; ++step) {
        rig.run(test::Rig::framesPerStep);
        if (step % 4 == 3)
            test::letTimeGoBy(60);
    }
    keepSizes("shark-bite-large-auto-on");
    setup(false);
    keepSizes("shark-bite-large-auto-off");
}

TEST_CASE("pictures of the large views of a compressor and of a filter while a song plays")
{
    for (const auto& [kind, place, bothNames] : {std::tuple{"compressor", "FX 4", "Shark Bite (Compressor)"},
                                                {"filter", "FX 5", "Hot Toad (Filter)"}}) {
        AppLook look;
        test::Rig rig;
        PageView page{rig.model};
        REQUIRE(rig.app.workspace.openSong(songForLargeViews()).ok());
        openMixerAndShelf(page);
        test::find<juce::Button>(page, "Show " + juce::String(place) + " " + bothNames).onClick();
        test::letTimeGoBy(300);
        auto& edit = test::find<juce::Button>(page, "Edit " + juce::String(place));
        edit.onClick();
        rig.app.workspace.togglePlay();
        for (int step = 0; step < 44; ++step) {
            rig.run(test::Rig::framesPerStep);
            if (step % 4 == 3)
                test::letTimeGoBy(60);
        }
        const auto keep = [&, name = juce::String(kind)](const juce::String& which, float scale = 1.0f) {
            keepToLookAt(page, name + "-" + which, scale);
        };
        for (const auto& size : windowSizes) {
            page.setSize(size.x, size.y);
            keep("large-" + juce::String(size.x) + "x" + juce::String(size.y));
        }
        page.setSize(1280, 800);
        keep("large-sharp-screen", 2.0f);
        {
            const test::SkinForATest usualAfterwards{{}};
            for (const auto& [name, skin] : look::readyMadeSkins()) {
                look::changeSkin(skin, page);
                keep("large-" + name + "-1280x800");
            }
        }
        edit.onClick();
        keep("in-the-rack-1280x800");
    }
}

TEST_CASE("pictures of the pedal of the tremolo, alone and on the page")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    REQUIRE(rig.app.workspace.openSong(songToMix()).ok());
    const auto change = [&](const Command& command) {
        REQUIRE(rig.app.workspace.change(command));
        test::letTimeGoBy(50);
    };
    const Tremolo chopped{.sync = false,
                          .speed = TremoloSpeed{65},
                          .depth = TremoloDepth{100},
                          .shape = TremoloShape{80},
                          .stereo = TremoloStereo{100}};
    change(setEffect(0, Tremolo{}));
    change(setEffect(1, chopped));
    change(setEffect(2, Gate{}));
    for (const int track : {0, 1, 2, 5})
        change(setSend(track, 0, Volume{100}));
    openMixerAndShelf(page);
    auto& pedal = test::find<mixer::EffectCard>(page, "FX 1");
    for (const bool isOn : {true, false}) {
        change(switchEffect(0, isOn));
        const juce::String state{isOn ? "on" : "off"};
        for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
            page.setSize(size.x, size.y);
            const auto name = "tremolo-" + state + "-" + juce::String(size.x) + "x" + juce::String(size.y);
            keepToLookAt(page, name);
            keepToLookAt(page, name + "-sharp-screen", 2.0f);
        }
        keepToLookAt(pedal, "tremolo-" + state, 4.0f);
    }
    keepToLookAt(test::find<mixer::EffectCard>(page, "FX 2"), "tremolo-without-sync", 4.0f);
}

TEST_CASE("pictures of the pedal of the filter, new, with Wobble turned up and switched off, alone and on the page")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    REQUIRE(rig.app.workspace.openSong(songToMix()).ok());
    const TrackFilter wobbling{.type = TrackFilter::Type::band,
                               .cutoff = Cutoff{900},
                               .resonance = Resonance{55},
                               .gain = FilterGain{25},
                               .slope = TrackFilter::Slope::of24,
                               .wobble = Wobble{80},
                               .shape = TrackFilter::Shape::ramp,
                               .follow = Follow{40}};
    auto inHertz = wobbling;
    inHertz.shape = TrackFilter::Shape::random;
    inHertz.sync = false;
    auto off = wobbling;
    off.isOn = false;
    REQUIRE(rig.app.workspace.change(setEffect(1, Reverb{})));
    for (const int track : {0, 1, 2, 5})
        REQUIRE(rig.app.workspace.change(setSend(track, 0, Volume{100})));
    openMixerAndShelf(page);
    rig.app.workspace.togglePlay();
    auto& pedal = test::find<mixer::EffectCard>(page, "FX 1");
    for (const auto& [name, filter] : {std::pair{"new", TrackFilter{}},
                                       {"off", TrackFilter{.isOn = false}},
                                       {"wobble", wobbling},
                                       {"wobble-in-hertz", inHertz},
                                       {"wobble-off", off}}) {
        REQUIRE(rig.app.workspace.change(setEffect(0, filter)));
        rig.run(test::Rig::framesPerStep);
        test::letTimeGoBy(60);
        const auto beginning = "filter-" + juce::String(name);
        for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
            page.setSize(size.x, size.y);
            const auto named = beginning + "-" + juce::String(size.x) + "x" + juce::String(size.y);
            keepToLookAt(page, named);
            keepToLookAt(page, named + "-sharp-screen", 2.0f);
        }
        keepToLookAt(pedal, beginning, 4.0f);
    }
}

TEST_CASE("pictures of a pumper and a tremolo with a part of a step, alone and on the page")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    REQUIRE(rig.app.workspace.openSong(songToMix()).ok());
    openMixerAndShelf(page);
    struct Case {
        const char* name;
        StepLength length;
    };
    for (const auto& [name, length] : {Case{"third", {1, 3}}, Case{"two-and-two-thirds", {8, 3}}}) {
        REQUIRE(rig.app.workspace.change(setEffect(0, Pumper{.steps = StepLength{4}})));
        REQUIRE(rig.app.workspace.change(setEffect(1, Tremolo{.steps = length})));
        test::letTimeGoBy(50);
        auto& speed = test::shownOf(test::find<mixer::SliderBox>(page, "FX 1 Pumper Speed"));
        speed.setValue(length.place(), juce::sendNotificationSync);
        test::letTimeGoBy(50);
        const juce::String beginning = "parts-" + juce::String{name} + "-";
        keepToLookAt(test::find<mixer::EffectCard>(page, "FX 1"), beginning + "pumper", 4.0f);
        keepToLookAt(test::find<mixer::EffectCard>(page, "FX 2"), beginning + "tremolo", 4.0f);
        for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
            page.setSize(size.x, size.y);
            keepToLookAt(page, beginning + "page-" + juce::String(size.x) + "x" + juce::String(size.y));
        }
    }
}

TEST_CASE("pictures of the neon of the tremolo over one glow, at a wave a second and at four")
{
    AppLook look;
    for (const auto& [steps, glow, pause] : {std::tuple{4, 1000, 100}, {1, 500, 50}}) {
        test::InMadeUpTime<test::MixerRig> rig;
        Song song = songWithFourPatterns();
        song.tempo = Tempo{60};
        song.effects[0] = Tremolo{.steps = TremoloSteps{steps}, .depth = TremoloDepth{100}};
        rig.play(song);
        rig.hear(1005);
        for (int time = 0; time <= glow; time += pause) {
            keepToLookAt(test::find<mixer::EffectCard>(*rig.panel, "FX 1"),
                         "tremolo-wave-of-" + juce::String(250 * steps) + "-ms-at-" + juce::String(time), 2.0f);
            rig.hear(pause);
        }
    }
}

TEST_CASE("pictures of the pedal of the pumper, alone and on the page")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    REQUIRE(rig.app.workspace.openSong(songToMix()).ok());
    const auto change = [&](const Command& command) {
        REQUIRE(rig.app.workspace.change(command));
        test::letTimeGoBy(50);
    };
    change(setEffect(0, Pumper{}));
    change(setEffect(1, Compressor{}));
    change(setEffect(2, Reverb{}));
    for (const int track : {0, 1, 2, 5})
        change(setSend(track, 0, Volume{100}));
    openMixerAndShelf(page);
    for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
        page.setSize(size.x, size.y);
        keepToLookAt(page, "pumper-on-page-" + juce::String(size.x) + "x" + juce::String(size.y), 2.0f);
    }
    auto& pedal = test::find<mixer::EffectCard>(page, "FX 1");
    keepToLookAt(pedal, "pumper", 4.0f);
    keepToLookAt(pedal, "pumper-in-its-own-size");
    for (int press = 0; press < 2; ++press) // Past the spectrum, which has pictures of its own.
        test::find<juce::Button>(pedal, "FX 1 View").onClick();
    keepToLookAt(pedal, "pumper-with-frogs", 4.0f);
    test::find<juce::Button>(pedal, "FX 1 View").onClick();
    change(setEffect(0, Pumper{.sync = false}));
    test::find<mixer::SliderBox>(page, "FX 1 Pumper Release").setValue(45, juce::sendNotificationSync); // Chooses it.
    keepToLookAt(pedal, "pumper-release", 4.0f);
    const auto keepSizes = [&](const juce::String& name) {
        for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
            page.setSize(size.x, size.y);
            keepToLookAt(page, name + "-on-page-" + juce::String(size.x) + "x" + juce::String(size.y), 2.0f);
        }
        keepToLookAt(pedal, name, 4.0f);
        keepToLookAt(pedal, name + "-in-its-own-size");
    };
    change(setEffect(0, Pumper{}));
    test::find<mixer::SliderBox>(page, "FX 1 Pumper Sidechain").setValue(1, juce::sendNotificationSync);
    pedal.flash(1);
    keepSizes("pumper-sidechain");
    change(setEffect(0, Pumper{.sidechain = Sidechain{16}, .bassOnly = PumperBass{480}}));
    pedal.flash(0);
    test::find<mixer::SliderBox>(page, "FX 1 Pumper Bass only").setValue(34, juce::sendNotificationSync); // The widest.
    keepSizes("pumper-bass-only");
    change(setEffect(0, Pumper{}));
    test::HiddenWindow window{page};
    const auto press = [&] { window.pressAt(pedal, {68.5f, 60}, 1000); };
    const auto letGo = [&] { window.releaseAt(pedal, {68.5f, 60}, 1100); };
    constexpr int onePicture = 40;
    const auto keepWay = [&](const juce::String& way) { // Of the dial, from one end to the other.
        for (int picture = 0; picture < 4; ++picture) {
            keepToLookAt(pedal, "pumper-dial-" + way + "-" + juce::String(picture), 2.0f);
            test::letTimeGoBy(onePicture);
        }
    };
    press();
    letGo();
    keepWay("goes-in");
    keepToLookAt(pedal, "pumper-off", 4.0f);
    for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
        page.setSize(size.x, size.y);
        keepToLookAt(page, "pumper-off-on-page-" + juce::String(size.x) + "x" + juce::String(size.y), 2.0f);
    }
    press();
    test::letTimeGoBy(4 * onePicture);
    keepToLookAt(pedal, "pumper-dial-under-the-finger", 2.0f);
    letGo();
    keepWay("comes-out");
}

TEST_CASE("pictures of the pump view while a song plays, then with Shift turned, and switched off")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    Song song = songForLargeViews();
    song.effects = {Pumper{.shape = PumperShape{40}}, Compressor{}, Reverb{}};
    for (const size_t track : {size_t{0}, size_t{1}})
        song.tracks[track].sends[0] = Volume{100};
    REQUIRE(rig.app.workspace.openSong(song).ok());
    page.setSize(1280, 800);
    openMixerAndShelf(page);
    auto& pedal = test::find<mixer::EffectCard>(page, "FX 1");
    rig.app.workspace.togglePlay();
    const auto playOn = [&](int pictures) {
        for (int each = 0; each < pictures; ++each) {
            rig.run(2400);
            test::letTimeGoBy(50);
        }
        rig.deliverChanges();
    };
    const auto keep = [&](const juce::String& moment) {
        for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
            page.setSize(size.x, size.y);
            keepToLookAt(page, "pump-view-" + moment + "-" + juce::String(size.x) + "x" + juce::String(size.y), 2.0f);
        }
        keepToLookAt(pedal, "pump-view-" + moment, 4.0f);
        return pedal.createComponentSnapshot({145, 32, 160, 42});
    };
    const auto isOther = [](const juce::Image& one, const juce::Image& other) {
        for (int x = 0; x < one.getWidth(); ++x)
            for (int y = 0; y < one.getHeight(); ++y)
                if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                    return true;
        return false;
    };
    playOn(44);
    const auto playing = keep("playing");
    REQUIRE(rig.app.workspace.change(setEffect(0, Pumper{.shape = PumperShape{40}, .shift = PumperShift{25}})));
    playOn(20);
    const auto shifted = keep("shifted");
    CHECK(isOther(playing, shifted));
    REQUIRE(rig.app.workspace.change(setEffect(0, Pumper{.isOn = false})));
    playOn(6);
    CHECK(isOther(keep("off"), shifted));
}

TEST_CASE("pictures of the spectrum of a pumper while a song plays, on a drum and after it")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    Song song = songForLargeViews();
    const auto builtIn = [](std::string_view name) {
        return std::ranges::find(builtInPresets(), name, [](const Preset& each) { return each.sound.name; })->sound;
    };
    song.instruments[2] = builtIn("Hat");
    song.instruments[3] = builtIn("Pluck");
    auto& pattern = song.patterns[0];
    for (int step = 0; step < stepCount; ++step) {
        pattern.at({2, step}) = step % 4 == 2 ? Slot{Note{.instrument = InstrumentNumber{3}}} : Slot{};
        pattern.at({3, step}) =
            step % 3 == 0 ? Slot{Note{.pitch = Pitch{60 + step % 7}, .instrument = InstrumentNumber{4}}} : Slot{};
    }
    song.effects = {Pumper{.depth = PumperDepth{40}, .sidechain = Sidechain{1}}, Compressor{}, Reverb{}};
    for (size_t track = 0; track < 4; ++track)
        song.tracks[track].sends[0] = Volume{100};
    REQUIRE(rig.app.workspace.openSong(song).ok());
    page.setSize(1280, 800);
    openMixerAndShelf(page);
    auto& pedal = test::find<mixer::EffectCard>(page, "FX 1");
    test::find<juce::Button>(pedal, "FX 1 View").onClick();
    rig.app.workspace.togglePlay();
    constexpr int picture = 2400;
    int played = 0;
    for (const auto& [moment, pictures] : {std::pair{"on-a-drum", 41}, {"after-a-drum", 48}}) {
        for (; played < pictures; ++played) {
            rig.run(picture);
            test::letTimeGoBy(50);
        }
        rig.deliverChanges();
        for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
            page.setSize(size.x, size.y);
            keepToLookAt(page,
                         "spectrum-" + juce::String(moment) + "-" + juce::String(size.x) + "x" + juce::String(size.y),
                         2.0f);
        }
        keepToLookAt(pedal, "spectrum-" + juce::String(moment), 4.0f);
    }
    CHECK(rig.app.engine.watchedSoundOnPedal(0).framesHeard() > 0);
}

TEST_CASE("pictures of the rings of a pumper on a beat and between two beats")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    Song song = songForLargeViews();
    song.tempo = Tempo{60};
    song.effects = {Pumper{}, Compressor{}, Reverb{}};
    REQUIRE(rig.app.workspace.openSong(song).ok());
    page.setSize(1280, 800);
    openMixerAndShelf(page);
    auto& panel = partOf<MixerPanel>(page);
    panel.showsLessMovement = [] { return false; }; // Whatever this computer is set to.
    auto now = LiveEngine::Clock::now();
    panel.clock = [&now] { return now; };
    auto& pedal = test::find<mixer::EffectCard>(page, "FX 1");
    const auto blueOf = [](mixer::EffectCard& card) {
        const auto ring = card.createComponentSnapshot({430, 32, 45, 45});
        int all = 0;
        for (int x = 0; x < ring.getWidth(); ++x)
            for (int y = 0; y < ring.getHeight(); ++y)
                all += ring.getPixelAt(x, y).getBlue();
        return all;
    };
    const auto blueWith = [&](float strength) {
        mixer::EffectCard alone{1};
        alone.setSize(pedal.getWidth(), pedal.getHeight());
        alone.show(Pumper{});
        alone.glow(strength);
        return blueOf(alone);
    };
    const int bright = blueWith(0.95f), soft = blueWith(0.45f);
    REQUIRE(soft < bright);
    rig.app.workspace.togglePlay();
    const auto playOn = [&](int pictures) {
        std::vector<float> left(2400), right(left.size());
        for (int each = 0; each < pictures; ++each) {
            rig.app.engine.process(left.data(), right.data(), static_cast<int>(left.size()), now);
            rig.model.refreshHeardPlayhead();
            now += std::chrono::milliseconds{50};
            test::letTimeGoBy(60);
        }
        rig.deliverChanges();
    };
    const auto keep = [&](const juce::String& moment) {
        for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
            page.setSize(size.x, size.y);
            keepToLookAt(page, "pumper-rings-" + moment + "-" + juce::String(size.x) + "x" + juce::String(size.y),
                         2.0f);
        }
        keepToLookAt(pedal, "pumper-rings-" + moment, 4.0f);
    };
    playOn(19); // A beat has 20 of these pictures.
    CHECK(blueOf(pedal) <= soft);
    keep("between-beats");
    playOn(2);
    CHECK(blueOf(pedal) >= bright);
    keep("on-a-beat");
}

TEST_CASE("pictures of an EQ on the shelf, and of its large view with a band that a press on its point has chosen")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    Eq eq;
    eq.bands[0] = {.type = EqBand::Type::highPass, .frequency = EqFrequency{45}, .q = EqQ{7}};
    eq.bands[1] = {.frequency = EqFrequency{180}, .gain = EqGain{11}, .q = EqQ{12}};
    eq.bands[2] = {.frequency = EqFrequency{700}, .gain = EqGain{-15}, .q = EqQ{14}};
    eq.bands[3] = {.frequency = EqFrequency{3200}, .gain = EqGain{8}, .q = EqQ{10}};
    eq.bands[4].gain = EqGain{-5};
    REQUIRE(rig.app.workspace.change(setEffect(0, eq)));
    REQUIRE(rig.app.workspace.change(setEffect(1, Delay{})));
    openMixerAndShelf(page);
    test::deliverMessages();
    auto& on = test::find<juce::Button>(page, "FX 1 on");
    keepToLookAt(*on.getParentComponent(), "eq-alone", 4.0f);
    auto& band = test::find<mixer::SliderBox>(page, "FX 1 EQ Band");
    const auto keepBand = [&](int number, const char* type) {
        band.setValue(number, juce::sendNotificationSync);
        test::deliverMessages();
        keepToLookAt(*on.getParentComponent(), "eq-alone-" + juce::String(type), 4.0f);
    };
    keepBand(2, "bell");
    keepBand(5, "shelf");
    band.setValue(1, juce::sendNotificationSync);
    for (const bool isLarge : {false, true}) {
        if (isLarge)
            test::find<juce::Button>(page, "Edit FX 1").onClick();
        const juce::String name{isLarge ? "eq-large-" : "eq-shelf-"};
        for (const auto& size : windowSizes) {
            page.setSize(size.x, size.y);
            if (isLarge) {
                auto& curve = test::find<mixer::EqCurve>(page, "Curve of the EQ");
                test::Hand hand{curve};
                hand.press(curve.placeOf(3200, 4));
                hand.release();
                test::deliverMessages();
            }
            keepToLookAt(page, name + juce::String(size.x) + "x" + juce::String(size.y));
        }
    }
}

TEST_CASE("MUTE and SOLO light up glowing indigo frosted glass when on and nearly black with cyan letter when off")
{
    AppLook look;
    AppModel model{std::make_unique<juce::PropertySet>()};
    PageView page{model};
    openMixerAndShelf(page);
    const auto button = [&](int track, const juce::String& name) -> juce::Button& {
        return test::find<juce::TextButton>(page, "Track " + juce::String(track) + " " + name);
    };
    const auto check = [&](int muted, int solo) {
        for (const auto& size : windowSizes) {
            page.setSize(size.x, size.y);
            for (int track = 1; track <= trackCount; ++track)
                for (const juce::String name : {"mute", "solo"}) {
                    CAPTURE(size.x);
                    CAPTURE(track);
                    CAPTURE(name);
                    const bool isOn = track == (name == "mute" ? muted : solo);
                    const auto drawnBox = look::drawnPart(button(track, name));
                    const auto glyphBand = drawnBox.reduced(3, 12);
                    const auto image = drawn(page, button(track, name), glyphBand);
                    // Sample lit/unlit glass just above the letter inside the glowing lamp core.
                    const auto glass = image.getPixelAt(image.getWidth() / 2, 1);
                    if (isOn) {
                        CHECK(glass.getBlue() > 160);
                        CHECK(glass.getBlue() > glass.getRed() + 80);
                    } else {
                        CHECK(glass.getBrightness() < 0.18f);
                    }
                    CHECK(strongestContrast(image, glass) >= isLeftOfThinStroke);
                    const auto enlarged = drawn(page, button(track, name), glyphBand, untilStrokesFillPixels);
                    const auto enlargedGlass = enlarged.getPixelAt(enlarged.getWidth() / 2, 2);
                    CHECK(strongestContrast(enlarged, enlargedGlass) >= canBeRead);
                }
        }
    };
    check(0, 0);
    button(2, "mute").onClick();
    button(5, "solo").onClick();
    test::deliverMessages();
    check(2, 5);
    button(5, "mute").onClick();
    button(2, "mute").onClick();
    test::deliverMessages();
    check(5, 5);
    button(5, "mute").onClick();
    button(5, "solo").onClick();
    test::deliverMessages();
    check(0, 0);
}

TEST_CASE("the sign of a silent track can be read in every window")
{
    AppLook look;
    AppModel model{std::make_unique<juce::PropertySet>()};
    PageView page{model};
    openMixerAndShelf(page);
    test::find<juce::TextButton>(page, "Track 2 mute").onClick();
    test::deliverMessages();
    const auto picture = [&page](const char* name) {
        for (const auto& size : windowSizes) {
            page.setSize(size.x, size.y);
            keepToLookAt(page, juce::String(name) + "-" + juce::String(size.x) + "x" + juce::String(size.y));
        }
    };
    picture("one-muted");

    auto& sign = test::find<mixer::SilentSign>(page, "Track 2 is muted.");
    auto& write = test::find<juce::Button>(page, "Write on track 2");
    auto* strip = sign.getParentComponent();
    CHECK(strip->getComponentAt(sign.getX(), sign.getY() + sign.getHeight() / 2) == &write);
    const auto loudspeaker = sign.getLocalBounds().withTrimmedRight(sign.getWidth() / 2);
    const auto cross = sign.getLocalBounds().withTrimmedLeft(sign.getWidth() * 2 / 3);
    for (const auto& size : windowSizes) {
        CAPTURE(size.x);
        page.setSize(size.x, size.y);
        CHECK(strongestContrast(drawn(page, sign, loudspeaker), look::colour::panel) >= canBeRead);
        CHECK(strongestContrast(drawn(page, sign, cross), look::colour::panel) >= canBeRead);
    }

    test::find<juce::TextButton>(page, "Track 5 solo").onClick();
    test::deliverMessages();
    picture("one-muted-one-solo");
}

TEST_CASE("pictures of the Voodoo FX 3000 EQ pedal with Threshold, Solo, Middle and Sides")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    REQUIRE(rig.app.workspace.openSong(songForLargeViews()).ok());
    Eq eq;
    eq.bands[0] = {.type = EqBand::Type::highPass,
                   .frequency = EqFrequency{120},
                   .q = EqQ{7},
                   .part = EqBand::Part::sides};
    eq.bands[2] = {.type = EqBand::Type::bell,
                   .frequency = EqFrequency{1000},
                   .gain = EqGain{10},
                   .q = EqQ{12},
                   .part = EqBand::Part::middle};
    eq.bands[4] = {.type = EqBand::Type::highShelf,
                   .frequency = EqFrequency{6000},
                   .gain = EqGain{-12},
                   .q = EqQ{7},
                   .part = EqBand::Part::middle,
                   .threshold = EqThreshold{-30}};
    Eq offEq = eq;
    offEq.isOn = false;
    REQUIRE(rig.app.workspace.change(setEffect(0, eq)));
    REQUIRE(rig.app.workspace.change(setEffect(1, offEq)));
    openMixerAndShelf(page);
    test::deliverMessages();

    auto& card = test::find<mixer::EffectCard>(page, "FX 1");
    card.chooseBand(4);
    card.showEqReaction({1.0f, 1.0f, 1.0f, 1.0f, 0.45f});
    test::find<juce::Button>(page, "FX 1 Solo").onClick();
    test::deliverMessages();

    for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
        page.setSize(size.x, size.y);
        keepToLookAt(page, "eq-voodoo-pedal-" + juce::String(size.x) + "x" + juce::String(size.y));
    }
    page.setSize(1280, 800);
    keepToLookAt(card, "eq-voodoo-alone-on", 4.0f);
    keepToLookAt(test::find<mixer::EffectCard>(page, "FX 2"), "eq-voodoo-alone-off", 4.0f);

    test::find<juce::Button>(page, "Edit FX 1").onClick();
    test::deliverMessages();
    partOf<mixer::EqCurve>(page).showReaction({1.0f, 1.0f, 1.0f, 1.0f, 0.45f});
    for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
        page.setSize(size.x, size.y);
        keepToLookAt(page, "eq-voodoo-large-" + juce::String(size.x) + "x" + juce::String(size.y));
    }
}

TEST_CASE("pictures of the Milkshake tremolo pedal and 16-step large view")
{
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    REQUIRE(rig.app.workspace.openSong(songForLargeViews()).ok());

    Tremolo waveMode{};
    waveMode.depth = TremoloDepth{80};
    waveMode.shape = TremoloShape{30};
    waveMode.stereo = TremoloStereo{60};

    Tremolo stepMode = waveMode;
    stepMode.useSteps = true;

    Tremolo offMode = stepMode;
    offMode.isOn = false;

    REQUIRE(rig.app.workspace.change(setEffect(0, stepMode)));
    REQUIRE(rig.app.workspace.change(setEffect(1, waveMode)));
    REQUIRE(rig.app.workspace.change(setEffect(2, offMode)));
    openMixerAndShelf(page);
    test::deliverMessages();

    auto& card = test::find<mixer::EffectCard>(page, "FX 1");
    card.showTremoloStep(6); // Step 7 lit in neon mint.
    for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
        page.setSize(size.x, size.y);
        keepToLookAt(page, "milkshake-pedal-" + juce::String(size.x) + "x" + juce::String(size.y));
    }
    page.setSize(1280, 800);
    keepToLookAt(card, "milkshake-alone-steps", 4.0f);
    keepToLookAt(test::find<mixer::EffectCard>(page, "FX 2"), "milkshake-alone-wave", 4.0f);
    keepToLookAt(test::find<mixer::EffectCard>(page, "FX 3"), "milkshake-alone-off", 4.0f);

    test::find<juce::Button>(page, "Edit FX 1").onClick();
    test::deliverMessages();
    partOf<mixer::TremoloPicture>(page).showPlayheadStep(6);
    card.showTremoloStep(6);
    for (const auto& size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
        page.setSize(size.x, size.y);
        keepToLookAt(page, "milkshake-large-" + juce::String(size.x) + "x" + juce::String(size.y));
    }

    // Length 8 view showing dimmed steps 9..16 and loop boundary.
    Tremolo len8 = stepMode;
    len8.patternLength = TremoloPatternLength::of8;
    REQUIRE(rig.app.workspace.change(setEffect(0, len8)));
    test::deliverMessages();
    partOf<mixer::TremoloPicture>(page).showPlayheadStep(2);
    card.showTremoloStep(2);
    page.setSize(1280, 800);
    keepToLookAt(page, "milkshake-large-len8-1280x800");
}

TEST_CASE("Final Bell II on and off with both keys lit at both mixer sizes")
{
    REQUIRE(mixer::kindOf(RingMod{}) != nullptr);
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    auto song = songToMix();
    RingMod bell{.transpose = RingModTranspose{7}, .wave = RingModWave{33}, .direction = RingMod::Direction::up,
                 .wobble = RingModWobble{20}, .sync = true, .followNotes = true, .mix = RingModMix{65}};
    song.effects[0] = bell;
    song.tracks[0].sends[0] = Volume{100};
    REQUIRE(rig.app.workspace.openSong(song).ok());
    openMixerAndShelf(page);
    for (bool on : {true, false}) {
        bell.isOn = on;
        if (!on)
            REQUIRE(rig.app.workspace.change(setEffect(0, bell)));
        for (const auto size : {juce::Point{1280, 800}, juce::Point{960, 600}}) {
            page.setSize(size.x, size.y);
            test::deliverMessages();
            CHECK(test::find<mixer::EffectCard>(page, "FX 1").getWidth() == 509);
            keepToLookAt(page, juce::String(on ? "ring-on-" : "ring-off-") + juce::String(size.x) + "x" +
                                   juce::String(size.y));
        }
    }
}

TEST_CASE("4xAA on and off at both mixer sizes")
{
    REQUIRE(mixer::kindOf(TinySpeaker{}) != nullptr);
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    auto song = songToMix();
    TinySpeaker pedal;
    song.effects[0] = pedal;
    song.tracks[0].sends[0] = Volume{100};
    REQUIRE(rig.app.workspace.openSong(song).ok());
    openMixerAndShelf(page);
    for (bool on : {true, false}) {
        pedal.isOn = on;
        if (!on)
            REQUIRE(rig.app.workspace.change(setEffect(0, pedal)));
        for (const auto size : {juce::Point{1280, 800}, juce::Point{960, 600}}) {
            page.setSize(size.x, size.y);
            test::deliverMessages();
            CHECK(test::find<mixer::EffectCard>(page, "FX 1").getWidth() == 500);
            keepToLookAt(page, juce::String(on ? "speaker-on-" : "speaker-off-") + juce::String(size.x) + "x" +
                                   juce::String(size.y));
        }
    }
}

TEST_CASE("Fry Switch on and off with all keys lit at both mixer sizes")
{
    REQUIRE(mixer::kindOf(Stutter{}) != nullptr);
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    auto song = songToMix();
    Stutter fill{.pitch = StutterPitch{7}, .fade = StutterFade{-35}, .slowDown = StutterSlow{40},
                 .reverse = true, .chop = true};
    song.effects[0] = fill;
    song.tracks[0].sends[0] = Volume{100};
    REQUIRE(rig.app.workspace.openSong(song).ok());
    page.setSize(1280, 800);
    openMixerAndShelf(page);
    rig.app.workspace.togglePlay();
    rig.run(2400);
    test::find(page, "FX 1 Stutter Hold").onClick();
    for (bool on : {true, false}) {
        fill.isOn = on;
        if (!on)
            REQUIRE(rig.app.workspace.change(setEffect(0, fill)));
        for (int frame = 0; frame < 4; ++frame) {
            rig.run(2400);
            test::letTimeGoBy(50);
        }
        CHECK(test::find(page, "FX 1 Stutter Hold").getToggleState());
        for (const auto size : {juce::Point{1280, 800}, juce::Point{960, 600}}) {
            page.setSize(size.x, size.y);
            test::deliverMessages();
            CHECK(test::find<mixer::EffectCard>(page, "FX 1").getWidth() == 556);
            keepToLookAt(page, juce::String(on ? "stutter-on-" : "stutter-off-") + juce::String(size.x) + "x" +
                                   juce::String(size.y));
        }
    }
}

TEST_CASE("Astro-Matic on and off with both keys lit at both mixer sizes")
{
    REQUIRE(mixer::kindOf(Flanger{}) != nullptr);
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    auto song = songToMix();
    Flanger pedal{.sync = true, .steps = FlangerSteps{8}, .feedback = FlangerFeedback{-65}, .throughZero = true};
    song.effects[0] = pedal;
    song.tracks[0].sends[0] = Volume{100};
    REQUIRE(rig.app.workspace.openSong(song).ok());
    openMixerAndShelf(page);
    for (bool on : {true, false}) {
        pedal.isOn = on;
        if (!on)
            REQUIRE(rig.app.workspace.change(setEffect(0, pedal)));
        for (const auto size : {juce::Point{1280, 800}, juce::Point{960, 600}}) {
            page.setSize(size.x, size.y);
            test::deliverMessages();
            CHECK(test::find<mixer::EffectCard>(page, "FX 1").getWidth() == 554);
            keepToLookAt(page, juce::String(on ? "flanger-on-" : "flanger-off-") + juce::String(size.x) + "x" +
                                   juce::String(size.y));
        }
    }
}

TEST_CASE("The Bubbler on and off at both mixer sizes")
{
    REQUIRE(mixer::kindOf(Vinyl{}) != nullptr);
    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    auto song = songToMix();
    Vinyl pedal{.stop = true};
    song.effects[0] = pedal;
    song.tracks[0].sends[0] = Volume{100};
    REQUIRE(rig.app.workspace.openSong(song).ok());
    openMixerAndShelf(page);
    for (bool on : {true, false}) {
        pedal.isOn = on;
        if (!on)
            REQUIRE(rig.app.workspace.change(setEffect(0, pedal)));
        for (const auto size : {juce::Point{1280, 800}, juce::Point{960, 600}}) {
            page.setSize(size.x, size.y);
            test::deliverMessages();
            CHECK(test::find<mixer::EffectCard>(page, "FX 1").getWidth() == 528);
            keepToLookAt(page, juce::String(on ? "vinyl-on-" : "vinyl-off-") + juce::String(size.x) + "x" +
                                   juce::String(size.y));
        }
    }
}
