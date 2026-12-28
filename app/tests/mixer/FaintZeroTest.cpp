// The faint 0% in the boxes beside FX 1 to FX 8. It shows where to drag, until a track has an amount for that effect.

#include "../Contrast.h"
#include "FaderMouse.h"
#include "MixerRig.h"
#include "core/edit/AutomationCommands.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

enum class Says { nothing, faintly, clearly };

struct FaintZeroRig : MixerRig {
    Says said(int track, int place)
    {
        auto& box = send(track, place);
        const auto besideEdge = box.getLocalBounds().withTrimmedLeft(box.getWidth() / 2).reduced(4);
        constexpr float untilStrokesFillPixels = 4;
        const auto image = box.createComponentSnapshot(besideEdge, true, untilStrokesFillPixels);
        double strongest = 1;
        for (int y = 0; y < image.getHeight(); ++y)
            for (int x = 0; x < image.getWidth(); ++x)
                strongest = std::max(strongest, contrast(look::colour::page, image.getPixelAt(x, y)));
        const double ofAmount = contrast(look::colour::page, look::colour::text);
        return strongest < 1.5 ? Says::nothing : strongest < 0.7 * ofAmount ? Says::faintly : Says::clearly;
    }

    // The same in every box of the row, except in those with an amount.
    Says saidInRow(int place)
    {
        deliverChanges();
        std::optional<Says> everywhere;
        for (int track = 1; track <= trackCount; ++track) {
            CAPTURE(track);
            if (send(track, place).amount() > 0) {
                CHECK(said(track, place) == Says::clearly);
                continue;
            }
            CHECK(said(track, place) == everywhere.value_or(said(track, place)));
            everywhere = said(track, place);
        }
        return everywhere.value();
    }

    void change(const Command& command) { REQUIRE(workspace.change(command)); }
    void putNote(int step, const ControlChanges& changes)
    {
        change(setAutomationNote(workspace.shownPlace(), {5, step}, {.changes = changes}));
    }

    Workspace& workspace = app.workspace;
};

} // namespace

TEST_CASE("each box of a new effect says 0% faintly, and the first drag in one of them clears the others")
{
    FaintZeroRig rig;
    CHECK(rig.saidInRow(1) == Says::faintly); // The delay of a new song.
    for (const auto* kind : {"Delay", "Reverb", "Filter", "EQ", "Compressor"}) {
        CAPTURE(kind);
        CHECK(rig.saidInRow(2) == Says::nothing);
        rig.add(kind, 2);
        CHECK(rig.saidInRow(2) == Says::faintly);

        FaderMouse mouse{rig.send(3, 2)};
        mouse.press(80);
        mouse.moveTo(40);
        CHECK(rig.saidInRow(2) == Says::nothing);
        CHECK(rig.said(3, 2) == Says::clearly);
        CHECK(rig.saidInRow(1) == Says::faintly);
        mouse.moveTo(200); // Back to 0 with the same hand, and up again.
        CHECK(rig.saidInRow(2) == Says::faintly);
        mouse.moveTo(40);
        mouse.release();
        CHECK(rig.saidInRow(2) == Says::nothing);

        rig.workspace.undo();
        CHECK(rig.saidInRow(2) == Says::faintly);
        rig.workspace.redo();
        CHECK(rig.saidInRow(2) == Says::nothing);
        FaderMouse{rig.send(3, 2)}.doubleClick();
        CHECK(rig.settings(2).sends[1].value() == 0);
        CHECK(rig.saidInRow(2) == Says::faintly);
        rig.change(setEffect(1, NoEffect{}));
    }
}

TEST_CASE("an amount stays alone until the last track of the row has none")
{
    FaintZeroRig rig;
    rig.change(setSend(0, 0, Volume{10}));
    rig.change(setSend(15, 0, Volume{100}));
    CHECK(rig.saidInRow(1) == Says::nothing);
    rig.change(setSend(0, 0, Volume{0}));
    CHECK(rig.saidInRow(1) == Says::nothing);
    rig.change(setSend(15, 0, Volume{0}));
    CHECK(rig.saidInRow(1) == Says::faintly);
}

TEST_CASE("the boxes of an effect that is off and of an empty place say nothing")
{
    FaintZeroRig rig;
    rig.change(switchEffect(0, false));
    CHECK(rig.saidInRow(1) == Says::nothing);
    rig.change(switchEffect(0, true));
    CHECK(rig.saidInRow(1) == Says::faintly);
    rig.change(setEffect(0, NoEffect{}));
    for (int place = 1; place <= effectPlaceCount; ++place)
        CHECK(rig.saidInRow(place) == Says::nothing);
}

TEST_CASE("an amount in an automation note clears the row, also while another slot is selected")
{
    FaintZeroRig rig;
    rig.workspace.showSide(PatternSide::automation);
    rig.workspace.putAutomationNote({5, 0});
    rig.workspace.setArmed(true);
    CHECK(rig.saidInRow(1) == Says::faintly);
    FaderMouse{rig.send(3, 1)}.drag(-60);
    CHECK(rig.saidInRow(1) == Says::nothing);
    CHECK(rig.said(3, 1) == Says::clearly);
    CHECK(rig.settings(2).sends[0].value() == 0);

    rig.workspace.setArmed(false);
    rig.workspace.tapSlot({5, 8});
    CHECK(rig.saidInRow(1) == Says::nothing);
    CHECK(rig.said(3, 1) == Says::nothing);
    rig.workspace.tapSlot({5, 0});
    CHECK(rig.saidInRow(1) == Says::nothing);
    CHECK(rig.said(3, 1) == Says::clearly);

    rig.putNote(0, {{"track.3.send_1", 0.0}, {"track.3.volume", 50.0}, {"track.3.send_2", 50.0}});
    CHECK(rig.saidInRow(1) == Says::faintly);
    CHECK(rig.send(3, 1).isInNote());
    rig.putNote(0, {{"own_track.2.send_1", 50.0}});
    CHECK(rig.saidInRow(1) == Says::nothing);
}

TEST_CASE("a row does not come and go while automation moves its only amount")
{
    FaintZeroRig rig;
    rig.put(0, 0, noteWith(60));
    rig.putNote(2, {{"track.3.send_1", 40.0}});
    rig.putNote(4, {{"track.3.send_1", 0.0}});
    rig.workspace.togglePlay();
    int highest = 0;
    for (int half = 0; half < 12; ++half) {
        CAPTURE(half);
        CHECK(rig.saidInRow(1) == Says::nothing);
        highest = std::max(highest, rig.send(3, 1).amount());
        rig.run(MixerRig::framesPerStep / 2);
    }
    CHECK(highest == 40);
    CHECK(rig.send(3, 1).amount() == 0);
}

TEST_CASE("a screen reader says 0% once, whether the box shows it or not")
{
    FaintZeroRig rig;
    const auto check = [&](Says inRow) {
        CHECK(rig.saidInRow(1) == inRow);
        auto& box = rig.send(4, 1);
        CHECK(box.getNumChildComponents() == 0);
        const auto handler = static_cast<juce::Component&>(box).createAccessibilityHandler();
        CHECK(handler->getTitle() == "Track 4 send to FX 1");
        CHECK(handler->getDescription().isEmpty());
        CHECK(handler->getValueInterface()->getCurrentValueAsString() == "0%");
    };
    check(Says::faintly);
    rig.change(setSend(0, 0, Volume{10}));
    check(Says::nothing);
}
