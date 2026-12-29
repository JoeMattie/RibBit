#include "Rig.h"

#include "controls/Tooltips.h"

using namespace iconsequence;

namespace {
struct TooltipRig {
    TooltipRig()
    {
        page.setSize(600, 400);
        for (auto* control : {&frequency, &gain}) {
            page.addAndMakeVisible(control);
            control->setSize(40, 40);
        }
    }

    juce::Component page, frequency, gain;
    Tooltips tooltips{&page};
};
} // namespace

// JUCE counts the time anew at each other text, and in tests no program is in front, which it asks for as well.
TEST_CASE("a tooltip can open while its text changes all the time, and follows the changes once it is open")
{
    TooltipRig rig;
    auto& tooltips = rig.tooltips;
    for (int hertz = 200; hertz < 210; ++hertz)
        CHECK(tooltips.steadyTipFor(rig.frequency, juce::String(hertz) + " Hz") == "200 Hz");
    tooltips.displayTip({100, 100}, "200 Hz");
    REQUIRE(tooltips.isVisible());
    CHECK(tooltips.steadyTipFor(rig.frequency, "210 Hz") == "210 Hz");
    CHECK(tooltips.steadyTipFor(rig.frequency, "211 Hz") == "211 Hz");
    tooltips.hideTip();
    REQUIRE_FALSE(tooltips.isVisible());
    CHECK(tooltips.steadyTipFor(rig.frequency, "212 Hz") == "211 Hz"); // It can open again.
}

TEST_CASE("each control has its own tooltip at once, and one that has a text only now does not keep the empty one")
{
    TooltipRig rig;
    auto& tooltips = rig.tooltips;
    CHECK(tooltips.steadyTipFor(rig.frequency, "200 Hz") == "200 Hz");
    CHECK(tooltips.steadyTipFor(rig.gain, "3 dB") == "3 dB");
    CHECK(tooltips.steadyTipFor(rig.frequency, "240 Hz") == "240 Hz");
    CHECK(tooltips.steadyTipFor(rig.frequency, {}).isEmpty()); // As during a press.
    CHECK(tooltips.steadyTipFor(rig.frequency, "250 Hz") == "250 Hz");
}
