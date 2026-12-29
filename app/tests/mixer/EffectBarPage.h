#pragma once

#include "../shell/PageWithButtons.h"
#include "FaderMouse.h"
#include "mixer/MixerPanel.h"

namespace iconsequence::test {

inline const juce::Point<float> besideControls{120.0f, 10.0f}; // On a Filter.
inline const juce::String previous = "Previous effect", next = "Next effect";

// The open mixer with a Delay, two Filters and an EQ, and four empty places after them.
struct BarPage : PageWithButtons {
    BarPage()
    {
        putEffect(1, Delay{});
        putEffect(2, TrackFilter{});
        putEffect(3, TrackFilter{});
        putEffect(4, Eq{});
        openOrCloseMixer();
        REQUIRE(isPanelOpen());
    }

    void openOrCloseMixer()
    {
        clickButton("Mixer");
        settle();
    }
    void putEffect(int place, const Effect& effect)
    {
        REQUIRE(workspace.change(setEffect(place - 1, effect)));
        settle();
    }
    void putOnMaster(int place, const Effect& effect)
    {
        REQUIRE(workspace.change(setMasterEffect(place - 1, effect)));
        settle();
    }
    void settle()
    {
        deliverMessages();
        deliverChanges();
    }

    // What the row says, such as "FX 2 Filter".
    juce::String shown() { return inRowAfter("Effect: "); }
    juce::String inRowAfter(const juce::String& before)
    {
        const auto bars = all<mixer::EffectBar>();
        REQUIRE(bars.size() == 1);
        for (const auto* child : bars.front()->getChildren())
            if (child->getTitle().startsWith(before))
                return child->getTitle().substring(before.length());
        FAIL("The row has no ", before);
        return {};
    }

    mixer::EffectShelf& shelf() { return *all<mixer::EffectShelf>().front(); }
    mixer::EffectCard& card(int place) { return find<mixer::EffectCard>(page, "FX " + juce::String(place)); }
    bool isWhole(int place)
    {
        const auto area = shelf().getLocalArea(&card(place), card(place).getLocalBounds());
        return juce::Range<int>{0, shelf().getWidth()}.contains(area.getHorizontalRange());
    }
    mixer::SliderBox& slider(const juce::String& name) { return find<mixer::SliderBox>(page, name); }

    void turnWheelOver(const juce::Component& target)
    {
        window.turnWheelAt(target, target.getLocalBounds().toFloat().getCentre(),
                           {0, FaderMouse::oneNotch, false, false, false}, time += 1000);
        settle();
    }
    void dragToTheLeft(const juce::Component& target, juce::Point<float> from)
    {
        window.pressAt(target, from, time += 1000);
        const auto inShelf = shelf().getLocalPoint(&target, from);
        for (const float way : {20.0f, 60.0f})
            window.dragTo(shelf(), inShelf.translated(-way, 0), time += 200);
        window.releaseAt(shelf(), inShelf.translated(-60.0f, 0), time += 500);
        settle();
    }
};

} // namespace iconsequence::test
