#include "Checks.h"

#include "options/OptionsArea.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

struct OptionsRig : Rig {
    OptionsArea area{app};
};

} // namespace

TEST_CASE("each square turns its own toggle on and off")
{
    OptionsRig rig;
    for (const ToggleInfo& info : toggleTable()) {
        INFO(info.label);
        for (const bool expected : {!info.onAtFirst, info.onAtFirst}) {
            click(rig.area, info.label);
            CHECK(rig.app.toggles.isOn(info.toggle) == expected);
            CHECK(find(rig.area, info.label).getToggleState() == expected);
        }
    }
}

TEST_CASE("the playhead square steps through the three styles")
{
    OptionsRig rig;
    const std::pair<const char*, PlayheadStyle> steps[] = {
        {"Playhead: line", PlayheadStyle::box},
        {"Playhead: box", PlayheadStyle::dash},
        {"Playhead: dash above", PlayheadStyle::line},
    };
    for (const auto& [shownNow, next] : steps) {
        click(rig.area, shownNow);
        CHECK(rig.app.toggles.playheadStyle() == next);
    }
}

TEST_CASE("the options are named, explained, large enough to tap and do not overlap")
{
    OptionsRig rig;
    checkButtons(rig.area);
}

TEST_CASE("the last row of the options opens Sound settings and About")
{
    struct Panels final : PanelHost {
        void openPanel(const juce::String& title, std::unique_ptr<juce::Component>) override { opened.add(title); }
        void closePanel() override {}
        juce::StringArray opened;
    } panels;
    Rig rig;
    auto context = rig.model.contextWith(panels);
    OptionsArea area{context};
    for (const juce::String title : {"Sound settings", "About"}) {
        click(area, title);
        CHECK(panels.opened.strings.getLast() == title);
        CHECK(find(area, title).getY() > find(area, "Playhead: line").getBottom());
    }
}
