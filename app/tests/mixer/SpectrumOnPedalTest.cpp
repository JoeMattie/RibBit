// The spectrum on the screen of the pumper while a song plays, and when nobody has to work it out.

#include "RackRig.h"
#include "mixer/pedals/StereoPumper.h"

using namespace iconsequence;
using mixer::ViewOfPumper;

namespace {
const juce::Rectangle<int> onlyPoints{145, 32, 160, 44}; // Not the letters above them, nor the light at both sides.

juce::Image pictureOf(mixer::EffectCard& card)
{
    return card.createComponentSnapshot(onlyPoints, true, 2);
}

bool areAlike(const juce::Image& one, const juce::Image& other)
{
    REQUIRE(one.getBounds() == other.getBounds());
    for (int y = 0; y < one.getHeight(); ++y)
        for (int x = 0; x < one.getWidth(); ++x)
            if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                return false;
    return true;
}

// As the pedal draws it by itself, before anything has played.
juce::Image emptySpectrum()
{
    mixer::EffectCard card{1};
    card.setSize(mixer::stereoPumperWidth, 150);
    card.show(Pumper{});
    card.showView(ViewOfPumper::spectrum);
    return pictureOf(card);
}

// A low note on each step goes through the pumper in FX 1, which makes it no quieter.
struct SpectrumRig : test::RackRig {
    SpectrumRig()
    {
        for (int step = 0; step < stepCount; ++step)
            change(setSlot(0, {2, step}, Note{.pitch = Pitch{40}}));
        change(setEffect(0, Pumper{.depth = PumperDepth{0}}));
        change(setSend(2, 0, Volume{100}));
        pumper().showView(ViewOfPumper::spectrum);
    }

    mixer::EffectCard& pumper() { return card("FX 1"); }
    bool isEmpty() { return areAlike(pictureOf(pumper()), emptySpectrum()); }
    // Whether this bar goes up to more than half of the height. The rows have 3 dB each.
    bool isHigh(int bar)
    {
        constexpr float widthOfPoint = 196.2f / 72, heightOfPoint = 46.22f / 20;
        const juce::Point<float> inBar{126.9f + (4 * static_cast<float>(bar) + 1.5f) * widthOfPoint,
                                       29.8f + 9.5f * heightOfPoint};
        const auto pixel = ((inBar - onlyPoints.getPosition().toFloat()) * 2).toInt();
        return pictureOf(pumper()).getPixelAt(pixel.x, pixel.y).getGreen() > 100;
    }
    void play()
    {
        app.engine.play({0, 0});
        hearAWhile();
    }
    bool isWorkedOut()
    {
        const auto before = app.engine.watchedSoundOnPedal(0).framesHeard();
        hearAWhile();
        return app.engine.watchedSoundOnPedal(0).framesHeard() > before;
    }
};

constexpr int barOfNote = 2, barOfFaintTones = 15; // The note has 82 Hz.
} // namespace

TEST_CASE("the spectrum shows the song in bars, also with less movement, and the screen is empty again after Stop")
{
    for (const bool isLess : {false, true}) {
        CAPTURE(isLess);
        SpectrumRig rig;
        rig.panel->showsLessMovement = [isLess] { return isLess; };
        rig.hearAWhile();
        CHECK(rig.isEmpty());
        rig.play();
        CHECK(rig.isHigh(barOfNote));
        CHECK_FALSE(rig.isHigh(barOfFaintTones));
        rig.app.engine.stop();
        for (int times = 0; times < 20; ++times)
            rig.hearAWhile();
        CHECK(rig.isEmpty());
    }
}

TEST_CASE("the spectrum shows the song with Bass only as well")
{
    SpectrumRig rig;
    rig.change(setEffect(0, Pumper{.depth = PumperDepth{0}, .bassOnly = PumperBass{100}}));
    rig.play();
    CHECK(rig.isHigh(barOfNote));
    CHECK_FALSE(rig.isHigh(barOfFaintTones));
}

TEST_CASE("nobody works the spectrum out while the pumper is off, out of view or shows something else")
{
    SpectrumRig rig;
    rig.play();
    CHECK(rig.isWorkedOut());

    SUBCASE("off")
    {
        rig.change(switchEffect(0, false));
        rig.hearAWhile();
        CHECK_FALSE(rig.isWorkedOut());
    }
    SUBCASE("in another rack")
    {
        rig.showRack("Tracks 13-16");
        rig.hearAWhile();
        CHECK_FALSE(rig.isWorkedOut());
        rig.showRack("FX 1-8");
        rig.hearAWhile();
        CHECK(rig.isWorkedOut());
    }
    SUBCASE("with another view")
    {
        for (const auto view : {ViewOfPumper::pump, ViewOfPumper::frogs}) {
            rig.pumper().showView(view);
            rig.hearAWhile();
            CHECK_FALSE(rig.isWorkedOut());
        }
        rig.app.engine.stop();
        for (int times = 0; times < 20; ++times)
            rig.hearAWhile();
        rig.pumper().showView(ViewOfPumper::spectrum);
        CHECK(rig.isEmpty()); // It does not come back with the sound from then.
    }
}

TEST_CASE("the spectrum begins anew with another song")
{
    SpectrumRig rig;
    rig.play();
    REQUIRE_FALSE(rig.isEmpty());
    auto another = rig.song();
    another.identity = Identity{};
    rig.openSong(another);
    CHECK(rig.isEmpty());
}
