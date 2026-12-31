// The small screens of the pedals that show how loud each tone is that comes out of them, and the frog of the EQ.

#include "RackRig.h"
#include "WantsDrawing.h"
#include "mixer/pedals/BoardEq.h"
#include "mixer/pedals/ConsoleFuzz.h"
#include "mixer/pedals/ToadFilter.h"

using namespace iconsequence;
using mixer::HeardTones;
using test::RackRig;

namespace {
bool areAlike(const juce::Image& one, const juce::Image& other)
{
    REQUIRE(one.getBounds() == other.getBounds());
    for (int y = 0; y < one.getHeight(); ++y)
        for (int x = 0; x < one.getWidth(); ++x)
            if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                return false;
    return true;
}

HeardTones::Levels allAt(float level)
{
    HeardTones::Levels levels;
    levels.fill(level);
    return levels;
}

// A low note on each step goes through the effect in FX 1.
struct TonesRig : RackRig {
    TonesRig(const Effect& effect, std::shared_ptr<const mixer::PedalDesign> itsDesign) : design(std::move(itsDesign))
    {
        for (int step = 0; step < stepCount; ++step)
            change(setSlot(0, {2, step}, Note{.pitch = Pitch{40}}));
        change(setEffect(0, effect));
        change(setSend(2, 0, Volume{100}));
        atRest = screen();
    }

    juce::Image screen(const juce::String& name = "FX 1")
    {
        return card(name).createComponentSnapshot(design->screen, true, 2);
    }
    bool isAtRest() { return areAlike(screen(), atRest); }
    std::uint64_t framesFor(int number) { return app.engine.watchedSoundOnPedal(number).framesHeard(); }
    void play()
    {
        app.engine.play({0, 0});
        hearAWhile();
    }
    void stop()
    {
        app.engine.stop();
        for (int times = 0; times < 20; ++times)
            hearAWhile();
    }

    const std::shared_ptr<const mixer::PedalDesign> design;
    juce::Image atRest;
};

constexpr float ofTheNote = 0.2f, ofHighTones = 0.95f; // From left to right.

struct BoardRig : TonesRig {
    BoardRig() : TonesRig(Eq{}, mixer::boardEq()) {}

    // A little below the flat curve and its points. As a mean, because the lines between the dots are dark.
    int redAt(float share, const juce::String& name = "FX 1")
    {
        const auto all = screen(name);
        const juce::Point middle{juce::roundToInt(share * static_cast<float>(all.getWidth())), all.getHeight() - 33};
        const auto part = all.getClippedImage(juce::Rectangle{12, 6}.withCentre(middle));
        int red = 0;
        for (int y = 0; y < part.getHeight(); ++y)
            for (int x = 0; x < part.getWidth(); ++x)
                red += part.getPixelAt(x, y).getRed();
        return red / (part.getWidth() * part.getHeight());
    }
    juce::Image frog() { return card("FX 1").createComponentSnapshot(design->frog, true, 2); }
};
} // namespace

TEST_CASE("the sound stands in darker dots on the screen of the EQ, and all below the curve is lit again after it")
{
    for (const bool isLess : {false, true}) {
        CAPTURE(isLess);
        BoardRig rig;
        rig.panel->showsLessMovement = [isLess] { return isLess; }; // It shows something, as the radar does.
        rig.hearAWhile();
        CHECK(rig.isAtRest());
        const int lit = rig.redAt(ofTheNote);
        REQUIRE(lit > 110);
        REQUIRE(rig.redAt(ofHighTones) > 110);
        rig.play();
        CHECK(rig.redAt(ofTheNote) < lit - 30);
        CHECK(rig.redAt(ofTheNote) > 60);
        CHECK(rig.redAt(ofHighTones) < 60);
        rig.stop();
        CHECK(rig.isAtRest());
    }
}

TEST_CASE("the frog of the EQ opens its mouth on a beat, but not with less movement")
{
    for (const bool isLess : {false, true}) {
        CAPTURE(isLess);
        BoardRig rig;
        rig.panel->showsLessMovement = [isLess] { return isLess; };
        const auto shut = rig.frog();
        rig.app.engine.play({0, 0});
        int picturesWithOpenMouth = 0;
        for (int picture = 0; picture < 10; ++picture) {
            rig.record(2400);
            test::letTimeGoBy(50);
            picturesWithOpenMouth += areAlike(rig.frog(), shut) ? 0 : 1;
        }
        CHECK((picturesWithOpenMouth > 0) == !isLess);
        CHECK_FALSE(rig.isAtRest());

        rig.change(switchEffect(0, false));
        rig.hearAWhile();
        CHECK(areAlike(rig.frog(), shut));
    }
}

TEST_CASE("an EQ that is off or out of view shows no sound, and nobody works it out")
{
    BoardRig rig;
    rig.play();
    CHECK(rig.framesFor(0) > 0);

    SUBCASE("off")
    {
        rig.change(switchEffect(0, false));
        rig.hearAWhile();
        const auto before = rig.framesFor(0);
        const auto dark = rig.screen();
        rig.hearAWhile();
        CHECK(rig.framesFor(0) == before);
        CHECK(areAlike(rig.screen(), dark));
    }
    SUBCASE("in another rack")
    {
        rig.showRack("Tracks 13-16"); // Nothing is in it.
        rig.hearAWhile();
        const auto before = rig.framesFor(0);
        rig.hearAWhile();
        CHECK(rig.framesFor(0) == before);
        rig.showRack("FX 1-8");
        rig.hearAWhile();
        CHECK(rig.framesFor(0) > before);
        CHECK_FALSE(rig.isAtRest());
    }
    SUBCASE("beside what the shelf shows")
    {
        for (int place = 1; place < effectPlaceCount; ++place)
            rig.change(setEffect(place, Eq{}));
        rig.shelf().slideTo(rig.shelf().getViewedComponent()->getWidth());
        rig.hearAWhile();
        const auto before = rig.framesFor(0);
        rig.hearAWhile();
        CHECK(rig.framesFor(0) == before);
        CHECK(rig.isAtRest());
    }
}

TEST_CASE("the EQs of Master show their sound as well, each its own")
{
    BoardRig rig;
    rig.change(setMasterEffect(0, Eq{}));
    rig.change(setMasterEffect(1, TrackFilter{.type = TrackFilter::Type::high, .cutoff = Cutoff{Cutoff::highest}}));
    rig.change(setMasterEffect(2, Eq{}));
    rig.showRack("Master");
    rig.shelf().slideTo(0);
    rig.play();
    CHECK(rig.redAt(ofTheNote, "Master 1") > 60);
    rig.shelf().slideTo(rig.shelf().getViewedComponent()->getWidth());
    rig.hearAWhile();
    CHECK(rig.redAt(ofTheNote, "Master 3") < 60);
}

TEST_CASE("the pedal goes on beside the large view of the same EQ, and after that has closed")
{
    BoardRig rig;
    rig.play();
    const auto& ofView = rig.app.engine.watchedSound();
    rig.press("Edit FX 1");
    REQUIRE(ofView.place() == 0);
    const auto before = rig.framesFor(0);
    rig.hearAWhile();
    CHECK(ofView.framesHeard() > 0);
    CHECK(rig.framesFor(0) > before);
    CHECK(rig.redAt(ofHighTones) < 60);
    rig.press("Edit FX 1");
    REQUIRE_FALSE(ofView.place().has_value());
    rig.hearAWhile();
    CHECK(rig.redAt(ofHighTones) < 60);
}

TEST_CASE("the screen of the EQ rests at once when another song comes or the sound device begins anew")
{
    BoardRig rig;
    rig.play();
    REQUIRE_FALSE(rig.isAtRest());
    SUBCASE("another song")
    {
        auto another = rig.song();
        another.identity = Identity{};
        rig.openSong(another);
    }
    SUBCASE("the sound device")
    {
        rig.app.sound.sendChangeMessage();
        rig.settle();
    }
    CHECK(rig.isAtRest());
    rig.play();
    CHECK_FALSE(rig.isAtRest());
}

TEST_CASE("the sound goes down when the sound device stops in the middle of it")
{
    BoardRig rig;
    rig.play();
    REQUIRE_FALSE(rig.isAtRest());
    test::letTimeGoBy(4000);
    CHECK(rig.isAtRest());
}

TEST_CASE("nothing goes to a pedal any more once the Mixer has closed")
{
    BoardRig rig;
    rig.play();
    rig.panel.reset();
    const auto before = rig.framesFor(0);
    rig.record(4800);
    CHECK(rig.framesFor(0) == before);
}

TEST_CASE("the sound and the frog draw only their own part of the pedal again, and only when anybody could see it")
{
    BoardRig rig;
    auto& card = rig.card("FX 1");
    juce::Rectangle<int> drawn;
    card.setCachedComponentImage(new test::WantsDrawing{drawn}); // The card owns it.
    const auto drawnBy = [&](const std::function<void()>& change) {
        drawn = {};
        change();
        return drawn;
    };
    CHECK(drawnBy([&] { card.showTones(allAt(-30), true); }) == rig.design->screen);
    CHECK(drawnBy([&] { card.showTones(allAt(-30.2f), true); }).isEmpty());
    CHECK(drawnBy([&] { card.showTones(allAt(-31), true); }) == rig.design->screen);
    CHECK(drawnBy([&] { card.openMouth(true); }) == rig.design->frog);
    CHECK(drawnBy([&] { card.openMouth(true); }).isEmpty());
    card.setCachedComponentImage(nullptr);
}

namespace {
// This filter lets all through.
struct ToadRig : TonesRig {
    ToadRig() : TonesRig(TrackFilter{.cutoff = Cutoff{Cutoff::highest}}, mixer::toadFilter()) {}

    // What is another one than at rest while only this column of HeardTones is loud.
    juce::Rectangle<int> changedBy(size_t loudColumn)
    {
        auto levels = allAt(HeardTones::bottom);
        levels[loudColumn] = -6;
        card("FX 1").showTones(levels, true);
        const auto now = screen();
        juce::Rectangle<int> changed;
        for (int y = 0; y < now.getHeight(); ++y)
            for (int x = 0; x < now.getWidth(); ++x)
                if (now.getPixelAt(x, y) != atRest.getPixelAt(x, y))
                    changed = changed.getUnion({x, y, 1, 1});
        return changed;
    }
    int pixelsOfSound()
    {
        const auto now = screen();
        int count = 0;
        for (int y = 0; y < now.getHeight(); ++y)
            for (int x = 0; x < now.getWidth(); ++x)
                count += now.getPixelAt(x, y) != atRest.getPixelAt(x, y) ? 1 : 0;
        return count;
    }
};
} // namespace

TEST_CASE("the sound moves behind the curve of the filter's pedal, also with less movement, and rests after Stop")
{
    for (const bool isLess : {false, true}) {
        CAPTURE(isLess);
        ToadRig rig;
        rig.panel->showsLessMovement = [isLess] { return isLess; };
        rig.hearAWhile();
        CHECK(rig.isAtRest());
        rig.play();
        CHECK_FALSE(rig.isAtRest());
        rig.stop();
        CHECK(rig.isAtRest());
    }
}

TEST_CASE("low tones stand at the left of the filter's screen, and high ones at the right")
{
    ToadRig rig;
    const auto low = rig.changedBy(100), high = rig.changedBy(300);
    REQUIRE_FALSE(low.isEmpty());
    REQUIRE_FALSE(high.isEmpty());
    CHECK(low.getRight() < high.getX());
    CHECK(low.getWidth() < 12); // A few of 220 pixels.
    CHECK(low.getY() < 12);     // Nearly at full scale.
}

TEST_CASE("the sound on the filter's screen grows with Gain, and the curve stays where it is")
{
    ToadRig rig;
    rig.play();
    const int before = rig.pixelsOfSound();
    rig.change(setEffect(0, TrackFilter{.cutoff = Cutoff{Cutoff::highest}, .gain = FilterGain{FilterGain::highest}}));
    rig.hearAWhile();
    CHECK(rig.pixelsOfSound() > before * 5 / 4);
    rig.stop();
    CHECK(rig.isAtRest());
}

TEST_CASE("the screen of a filter that is off stays dark")
{
    ToadRig rig;
    rig.play();
    rig.change(switchEffect(0, false));
    rig.hearAWhile(); // It fades out.
    const auto dark = rig.screen();
    const auto before = rig.framesFor(0);
    rig.hearAWhile();
    CHECK(rig.framesFor(0) == before);
    CHECK(areAlike(rig.screen(), dark));
}

TEST_CASE("the Fuzz frog rides its sound only while playing, in view and with movement")
{
    TonesRig rig{Fuzz{}, mixer::consoleFuzz()};
    const auto listen = [&] {
        for (int frame = 0; frame < 6; ++frame) {
            rig.run(2400);
            test::letTimeGoBy(50);
        }
    };
    auto& tap = rig.app.engine.watchedSoundOnPedal(0);
    rig.app.workspace.togglePlay();
    listen();
    CHECK(tap.framesHeard() > 0);
    CHECK_FALSE(rig.isAtRest());

    rig.change(setEffect(0, Eq{}));
    listen();
    rig.change(setEffect(0, Fuzz{}));
    test::letTimeGoBy(60); // Only the EQ has sounded so far.
    CHECK(rig.isAtRest());
    listen();
    CHECK_FALSE(rig.isAtRest());

    rig.change(setSend(2, 0, Volume{0}));
    listen();
    listen();
    CHECK(rig.isAtRest());
    rig.change(setSend(2, 0, Volume{100}));
    listen();
    CHECK_FALSE(rig.isAtRest());

    rig.panel->showsLessMovement = [] { return true; };
    listen();
    CHECK_FALSE(tap.place());
    CHECK(rig.isAtRest());
    rig.panel->showsLessMovement = [] { return false; };
    listen();
    CHECK_FALSE(rig.isAtRest());

    rig.showRack("Master");
    listen();
    CHECK_FALSE(tap.isWatched(0));
    CHECK(rig.isAtRest());
    rig.showRack("FX 1-8");
    listen();
    rig.change(switchEffect(0, false));
    listen();
    CHECK_FALSE(tap.place());
    const auto dark = rig.screen();
    CHECK_FALSE(areAlike(rig.atRest, dark));
    listen();
    CHECK(areAlike(dark, rig.screen()));

    rig.change(switchEffect(0, true));
    listen();
    rig.app.workspace.togglePlay();
    listen();
    CHECK(rig.isAtRest());
}

TEST_CASE("the Fuzz frog rises with the louder side and the wave follows its samples")
{
    WatchedSound sound;
    sound.watch(0);
    std::array<float, 3120> left{}, right{};
    const auto picture = [&] {
        sound.add(left, right);
        return mixer::waveOf(sound, 48000);
    };
    CHECK(picture() == mixer::SurfWave{});
    right[2000] = -0.01f;
    const auto low = picture();
    CHECK(low[mixer::frogColumn] > 0);
    right[2000] = -0.8f;
    std::fill_n(right.begin() + 2010, 40, 0.4f);
    const auto high = picture();
    CHECK(high[mixer::frogColumn] > low[mixer::frogColumn]);
    CHECK(high[mixer::frogColumn + 1] < 0);
    CHECK(high[mixer::frogColumn - 1] == 0);
    std::swap(left, right);
    CHECK(picture() == high);
}
