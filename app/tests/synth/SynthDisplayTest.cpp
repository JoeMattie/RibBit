#include "SynthRig.h"
#include "synth/ControlLayout.h"
#include "synth/WaveShape.h"

using namespace iconsequence;
using test::Pointer;
using test::SynthRig;

namespace {
struct DisplayRig : SynthRig {
    DisplayRig() : SynthRig{controlTable(), builtInPresets()} { openPage(); }

    SynthDisplay& display() { return test::find<SynthDisplay>(*page, "Display"); }
    juce::Viewport& waveList() { return *choices("waveform")->findParentComponentOfClass<juce::Viewport>(); }

    juce::Image picture() { return display().createComponentSnapshot(display().getLocalBounds()); }
    // Once it no longer shows that somebody has just changed something.
    juce::Image calmPicture()
    {
        test::letTimeGoBy(700);
        return picture();
    }

    void set(Control control, double value)
    {
        instrument.set(controlInfo(control), value);
        settle();
    }
    void choose(Waveform wave) { set(Control::waveform, static_cast<double>(wave)); }

    bool isInView(const juce::String& wave)
    {
        const auto& button = test::buttonNamed(*page, "Wave " + wave);
        return waveList().getViewArea().contains(button.getBounds());
    }
};

bool isSame(const juce::Image& one, const juce::Image& other)
{
    REQUIRE(one.getBounds() == other.getBounds());
    for (int y = 0; y < one.getHeight(); ++y)
        for (int x = 0; x < one.getWidth(); ++x)
            if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                return false;
    return true;
}

// Where the line first goes down through silence, as a part of the width.
double endOfFirstHalf(const WaveShape& shape, juce::Rectangle<float> area)
{
    const auto length = shape.line.getLength();
    for (float along = 1; along < length; along += 0.5f)
        if (const auto point = shape.line.getPointAlongPath(along); point.y > shape.silence)
            return (point.x - area.getX()) / area.getWidth();
    return 1;
}
} // namespace

TEST_CASE("the display stands beside the waves, and ten of the waves are in view, large enough for a finger")
{
    DisplayRig rig;
    const auto& waves = *rig.choices("waveform");
    const auto list = rig.page->getLocalArea(&rig.waveList(), rig.waveList().getLocalBounds());
    const auto display = rig.page->getLocalArea(&rig.display(), rig.display().getLocalBounds());
    CHECK(rig.page->getLocalBounds().contains(display));
    CHECK(display.getY() == list.getY());
    CHECK(display.getHeight() == list.getHeight());
    CHECK(display.getX() > list.getRight());
    CHECK(display.getRight() < rig.page->getLocalArea(rig.tile("tune"), rig.tile("tune")->getLocalBounds()).getX());
    CHECK(display.getWidth() > 200);

    int inView = 0;
    for (auto* button : waves.getChildren()) {
        CHECK(button->getWidth() >= look::size::touchTarget);
        CHECK(button->getHeight() >= look::size::touchTarget - 4); // Less the gap between them.
        inView += rig.waveList().getViewArea().contains(button->getBounds()) ? 1 : 0;
    }
    CHECK(waves.getNumChildComponents() == 15);
    CHECK(inView == 10);
}

TEST_CASE("the list scrolls to a wave that is chosen, and stays where somebody scrolls it")
{
    DisplayRig rig;
    CHECK(rig.isInView("Sine"));
    CHECK_FALSE(rig.isInView("Clap"));
    rig.choose(Waveform::clap);
    CHECK(rig.isInView("Clap"));
    CHECK_FALSE(rig.isInView("Sine"));

    rig.waveList().setViewPosition(0, 0);
    rig.set(Control::volume, -6);
    CHECK(rig.isInView("Sine"));

    Pointer{*rig.choices("waveform")}.turnWheel(-1);
    rig.settle();
    CHECK(rig.valueOf("waveform") == static_cast<double>(Waveform::hiss));
    CHECK(rig.isInView("Hiss"));
}

TEST_CASE("the display follows the wave, and Width in the middle of a drag, and nothing else")
{
    DisplayRig rig;
    rig.choose(Waveform::sine);
    const auto sine = rig.calmPicture();
    rig.choose(Waveform::saw);
    CHECK_FALSE(isSame(rig.calmPicture(), sine));
    rig.choose(Waveform::sine);
    CHECK(isSame(rig.calmPicture(), sine));
    CHECK(rig.display().getDescription() == "One cycle of Sine, Width 50%");

    Pointer pointer{*rig.tile("width")};
    pointer.press();
    pointer.moveBy(-100, 0);
    rig.settle();
    const auto narrower = rig.picture();
    CHECK_FALSE(isSame(narrower, sine));
    pointer.moveBy(-60, 0);
    rig.settle();
    CHECK_FALSE(isSame(rig.picture(), narrower));
    pointer.release();
    rig.app.workspace.undo();
    rig.settle();
    CHECK(isSame(rig.calmPicture(), sine));

    rig.set(Control::volume, -6);
    CHECK(isSame(rig.picture(), sine));
}

TEST_CASE("the display lights up for a moment when somebody changes the wave, and not for another sound")
{
    DisplayRig rig;
    const auto edge = [&] { return rig.picture().getPixelAt(rig.display().getWidth() / 2, 0); };
    const auto calm = edge();
    rig.choose(Waveform::organ);
    CHECK(edge() != calm);
    test::waitInRealTime(700);
    CHECK(edge() == calm);

    rig.instrument.loadNext(1);
    rig.settle();
    CHECK(edge() == calm);
}

TEST_CASE("the first half of a wave takes as much of its picture as Width says")
{
    const juce::Rectangle<float> area{10, 20, 200, 60};
    for (const auto wave : {Waveform::sine, Waveform::triangle, Waveform::pulse})
        for (const auto width : {50.0, 30.0, 12.5, 5.0}) {
            CAPTURE(static_cast<int>(wave));
            CAPTURE(width);
            const auto shape = waveShape(wave, width, area);
            CHECK(std::abs(endOfFirstHalf(shape, area) - width / 100) < 0.01);
            CHECK(shape.silence == doctest::Approx(area.getCentreY()).epsilon(0.01));
        }
}

TEST_CASE("every wave stays inside its picture at every width, and noise looks the same at all of them")
{
    const juce::Rectangle<float> area{10, 20, 200, 60};
    for (int wave = 0; wave < static_cast<int>(Waveform::count); ++wave)
        for (const auto width : {50.0, 37.4, 20.0, 6.25, 5.0}) {
            CAPTURE(wave);
            CAPTURE(width);
            const auto waveform = static_cast<Waveform>(wave);
            const auto line = waveShape(waveform, width, area).line;
            CHECK(area.expanded(0.01f).contains(line.getBounds()));
            CHECK(line.getBounds().getHeight() == doctest::Approx(area.getHeight()));
            const auto isAsAt50 = line == waveShape(waveform, 50, area).line;
            CHECK(isAsAt50 == (width == 50 || !hasWidth(waveform)));
        }
}
