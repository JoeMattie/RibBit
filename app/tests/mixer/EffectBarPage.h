#pragma once

#include "../shell/PageWithButtons.h"
#include "FaderMouse.h"
#include "mixer/EffectNames.h"
#include "mixer/MixerPanel.h"

namespace iconsequence::test {

inline const juce::Point<float> besideControls{120.0f, 10.0f}; // On a Filter.
inline const juce::String previous = "Previous effect", next = "Next effect", beforeName = "Effect: ";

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
        clickButton("FX Shelf");
        if (isPanelOpen())
            clickButton("SENDS");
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
    void putAt(int place, const Effect& effect) // As in Racks.h.
    {
        REQUIRE(workspace.change(setEffectAt(place, effect)));
        settle();
    }
    void settle()
    {
        deliverMessages();
        deliverChanges();
    }

    juce::Button& inRow(const juce::String& before)
    {
        const auto bars = all<mixer::EffectBar>();
        REQUIRE(bars.size() == 1);
        for (auto* child : bars.front()->getChildren())
            if (child->getTitle().startsWith(before))
                return dynamic_cast<juce::Button&>(*child);
        throw std::runtime_error("The row has no " + before.toStdString());
    }
    juce::String inRowAfter(const juce::String& before) { return inRow(before).getTitle().substring(before.length()); }
    // Which effect the row shows, such as "FX 2 Filter". It says "FX 2 Hot Toad (Filter)".
    juce::String shown()
    {
        auto words = inRowAfter(beforeName);
        for (const auto& kind : mixer::effectKinds())
            words = words.replace(mixer::bothNamesOf(kind), kind.name);
        return words;
    }
    juce::Button& nameButton() { return inRow(beforeName); }
    // The columns of the button that have something of the name in them.
    juce::Range<int> drawn()
    {
        auto& button = nameButton();
        const auto image = button.createComponentSnapshot(button.getLocalBounds(), false);
        const float ground = look::colour::control.getBrightness();
        constexpr int edge = 3;
        juce::Range<int> columns;
        for (int x = edge; x < image.getWidth() - edge; ++x)
            for (int y = image.getHeight() / 4; y < image.getHeight() * 3 / 4; ++y)
                if (std::abs(image.getPixelAt(x, y).getBrightness() - ground) > 0.3f)
                    columns = columns.isEmpty() ? juce::Range{x, x + 1} : columns.getUnionWith({x, x + 1});
        return columns;
    }
    bool isLargeViewOpen() { return find(*all<mixer::MixerBoard>().front(), "Back to all effects").isShowing(); }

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
