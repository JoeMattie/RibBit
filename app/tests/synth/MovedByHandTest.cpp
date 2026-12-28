#include "SynthRig.h"
#include "synth/instruments/ControlTable.h"

using namespace iconsequence;
using namespace iconsequence::test;

TEST_CASE("while the song plays, a double click on a control with its usual value ends what automation has made of it")
{
    SynthRig rig{controlTable()};
    rig.openPage();
    rig.put(0, 0, noteWith(60));
    const auto& volume = controlInfo(Control::volume);
    REQUIRE(rig.app.editor.apply(setAutomationNote(
        0, {0, 0}, {.changes = {{"instrument.1.volume", volume.lowest}}})).ok());
    rig.settle();
    const Song before = rig.app.editor.song();
    const int steps = undoStepsIn(rig.app.editor);
    rig.app.workspace.togglePlay();
    rig.runSteps(2);
    CHECK(rig.run(4800) < 0.001f);
    Pointer{*rig.tile("volume")}.doubleTap();
    rig.settle();
    rig.run(2400);
    CHECK(rig.run(4800) > 0.01f);
    CHECK(rig.app.editor.song() == before);
    CHECK(undoStepsIn(rig.app.editor) == steps);
}
