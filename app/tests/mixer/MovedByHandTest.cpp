#include "FaderMouse.h"
#include "MixerRig.h"

using namespace iconsequence;
using namespace iconsequence::test;

TEST_CASE("while the song plays, a double click on a fader at its usual place ends what automation has made of it")
{
    for (const auto* control : {"track.1.volume", "master.volume"}) {
        CAPTURE(control);
        MixerRig rig;
        rig.put(0, 0, noteWith(60));
        REQUIRE(rig.app.editor.apply(setAutomationNote(0, {0, 0}, {.changes = {{control, 0.0}}})).ok());
        rig.deliverChanges();
        const Song before = rig.app.editor.song();
        const auto step = rig.app.editor.undoStepNumber();
        rig.app.workspace.togglePlay();
        rig.runSteps(2);
        CHECK(rig.run(4800) < 0.001f);
        FaderMouse{rig.fader(juce::String{control}.startsWith("master") ? "Master" : "Track 1")}.doubleClick();
        rig.run(4800); // The fader takes a moment.
        CHECK(rig.run(4800) > 0.001f);
        CHECK(rig.app.editor.song() == before);
        CHECK(rig.app.editor.undoStepNumber() == step);
    }
}
