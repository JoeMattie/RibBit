#include "HiddenWindow.h"
#include "SynthRig.h"

using namespace iconsequence;
using test::SynthRig;

namespace {
// The real controls, so that Tune has Sub beside it. Tune is 7 and would go back to 0.
struct ClickedRealPage : SynthRig {
    ClickedRealPage() : SynthRig(controlTable(), builtInPresets())
    {
        openPage();
        window = std::make_unique<test::HiddenWindow>(*page);
        tune = tile("tune");
        sub = tile("sub_level");
        instrument.set(tune->control(), 7);
        settle();
        useSystemDoubleClickTime([] { return 500.0; });
    }
    ~ClickedRealPage() { juce::MouseEvent::setDoubleClickTimeout(timeBefore); }

    static constexpr juce::int64 start = 1'000'000;
    const int timeBefore = juce::MouseEvent::getDoubleClickTimeout();
    std::unique_ptr<test::HiddenWindow> window;
    ControlTile* tune = nullptr;
    ControlTile* sub = nullptr;
};

// An offset from the middle of one control at the edge it shares with another.
juce::Point<int> nearSharedEdge(const juce::Component& target, const juce::Component& other)
{
    const auto centre = target.getLocalBounds().getCentre();
    const auto otherCentre = target.getLocalPoint(&other, other.getLocalBounds().getCentre());
    auto point = centre;
    if (std::abs(otherCentre.x - centre.x) > std::abs(otherCentre.y - centre.y))
        point.x =
            otherCentre.x > centre.x ? target.getLocalBounds().getRight() - 1 : target.getLocalBounds().getX() + 1;
    else
        point.y =
            otherCentre.y > centre.y ? target.getLocalBounds().getBottom() - 1 : target.getLocalBounds().getY() + 1;
    return point - centre;
}
} // namespace

TEST_CASE("a slow double click does not count when another control was pressed in between")
{
    std::vector<juce::MouseInputSource::InputSourceType> sources{juce::MouseInputSource::InputSourceType::mouse};
#if !JUCE_MAC
    sources.push_back(juce::MouseInputSource::InputSourceType::touch); // A Mac has no touch mouse source.
#endif
    for (const auto source : sources) {
        CAPTURE(source);
        ClickedRealPage rig;
        const auto onTune = nearSharedEdge(*rig.tune, *rig.sub);
        const auto onSub = nearSharedEdge(*rig.sub, *rig.tune);
        rig.window->press(*rig.tune, rig.start, {}, source);
        rig.window->release(*rig.tune, rig.start + 80, {}, source);
        test::wait(150);
        rig.window->press(*rig.sub, rig.start + 290, onSub, source);
        rig.window->release(*rig.sub, rig.start + 340, onSub, source);
        for (int attempt = 0; attempt < 50 && !rig.tune->isTyping(); ++attempt)
            test::wait(5);
        REQUIRE(rig.tune->isTyping());

        rig.window->press(*rig.tune, rig.start + 515, onTune, source);
        rig.window->release(*rig.tune, rig.start + 580, onTune, source);
        CHECK(rig.valueOf("tune") == 7);
        CHECK(rig.tune->isTyping());
    }
}

TEST_CASE("a press just beside a control and the next one on it are no double click")
{
    enum class Beside { background, button, otherControl };
    std::vector<juce::MouseInputSource::InputSourceType> sources{juce::MouseInputSource::InputSourceType::mouse};
#if !JUCE_MAC
    sources.push_back(juce::MouseInputSource::InputSourceType::touch); // A Mac has no touch mouse source.
#endif
    for (const auto source : sources)
        for (const auto beside : {Beside::background, Beside::button, Beside::otherControl})
            for (const auto fieldIsOpen : {true, false}) {
                CAPTURE(source);
                CAPTURE(beside);
                CAPTURE(fieldIsOpen);
                ClickedRealPage rig;
                const auto left = rig.tune->getLocalBounds().getX() - rig.tune->getLocalBounds().getCentreX();
                auto onTune = juce::Point<int>{left + 2, 0};
                auto notOnTune = juce::Point<int>{left - 3, 0};
                juce::TextButton button;
                if (beside == Beside::button) {
                    button.setWantsKeyboardFocus(false); // So the field stays open.
                    rig.tune->getParentComponent()->addAndMakeVisible(button);
                    button.setBounds(rig.tune->getBounds().withWidth(10).translated(-11, 0));
                }
                if (beside == Beside::otherControl) {
                    onTune = nearSharedEdge(*rig.tune, *rig.sub);
                    notOnTune = rig.tune->getLocalPoint(rig.sub, rig.sub->getLocalBounds().getCentre() +
                                                                     nearSharedEdge(*rig.sub, *rig.tune)) -
                                rig.tune->getLocalBounds().getCentre();
                }

                auto time = rig.start;
                if (fieldIsOpen) {
                    rig.window->click(*rig.tune, time, {}, source);
                    test::wait(400);
                    REQUIRE(rig.tune->isTyping());
                    time += 2000;
                }
                rig.window->click(*rig.tune, time, notOnTune, source);
                rig.settle(); // The field may have lost the focus.
                rig.window->click(*rig.tune, time + 225, onTune, source);
                CHECK(rig.valueOf("tune") == 7);
                test::wait(400);
                CHECK(rig.valueOf("tune") == 7);
                CHECK(rig.tune->isTyping());

                // Two presses on the control itself count again.
                rig.tune->letGo();
                rig.window->click(*rig.tune, time + 4000, {}, source);
                test::wait(400);
                rig.window->click(*rig.tune, time + 4350, {}, source);
                CHECK(rig.valueOf("tune") == 0);
            }
}

TEST_CASE("quick taps on two controls across the edge they share open both and reset neither")
{
    std::vector<juce::MouseInputSource::InputSourceType> sources{juce::MouseInputSource::InputSourceType::mouse};
#if !JUCE_MAC
    sources.push_back(juce::MouseInputSource::InputSourceType::touch); // A Mac has no touch mouse source.
#endif
    for (const auto source : sources)
        for (const auto between : {150, 225, 450})
            for (const auto comesBack : {false, true}) {
                CAPTURE(source);
                CAPTURE(between);
                CAPTURE(comesBack);
                ClickedRealPage rig;
                rig.instrument.set(rig.sub->control(), rig.sub->control().highest / 2);
                const auto subBefore = rig.valueOf("sub_level");
                REQUIRE(subBefore != rig.instrument.presetValue(rig.sub->control()));
                const auto onTune = nearSharedEdge(*rig.tune, *rig.sub);
                const auto onSub = nearSharedEdge(*rig.sub, *rig.tune);
                const auto fieldOpens = between > 280;

                rig.window->click(*rig.tune, rig.start, onTune, source);
                if (fieldOpens)
                    test::wait(400);
                CHECK(rig.tune->isTyping() == fieldOpens);
                rig.window->click(*rig.sub, rig.start + between, onSub, source);
                if (fieldOpens || !comesBack)
                    test::wait(400);
                CHECK(rig.sub->isTyping() == (fieldOpens || !comesBack));
                if (comesBack) {
                    rig.window->click(*rig.tune, rig.start + 2 * between, onTune, source);
                    test::wait(400);
                    CHECK(rig.tune->isTyping());
                }
                CHECK(rig.valueOf("tune") == 7);
                CHECK(rig.valueOf("sub_level") == subBefore);
            }
}
