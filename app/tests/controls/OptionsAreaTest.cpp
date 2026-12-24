#include "Checks.h"

#include "options/OptionsArea.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

struct OptionsRig : Rig {
    OptionsRig()
    {
        const auto place = layout::areaBounds().options;
        area.setSize(place.getWidth(), place.getHeight());
    }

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

TEST_CASE("the playhead square steps through the four styles")
{
    OptionsRig rig;
    const std::pair<const char*, PlayheadStyle> steps[] = {
        {"Playhead: box", PlayheadStyle::lineBehindNotes},
        {"Playhead: line behind the notes", PlayheadStyle::lineInFrontOfNotes},
        {"Playhead: line in front of the notes", PlayheadStyle::dash},
        {"Playhead: dash above", PlayheadStyle::box},
    };
    for (const auto& [shownNow, next] : steps) {
        click(rig.area, shownNow);
        CHECK(rig.app.toggles.playheadStyle() == next);
    }
}

TEST_CASE("the options are square, named, explained, large enough to tap and do not overlap")
{
    OptionsRig rig;
    checkButtons(rig.area);
    for (const auto* child : rig.area.getChildren())
        CHECK(child->getWidth() == child->getHeight());
}
