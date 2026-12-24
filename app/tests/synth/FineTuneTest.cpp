#include "SynthRig.h"
#include "songfile/format/SoundText.h"

using namespace iconsequence;
using test::Pointer;

namespace {
const auto& fine = controlInfo(Control::fineTune);

struct FineRig : test::SynthRig {
    FineRig() : SynthRig(controlTable(), builtInPresets())
    {
        openPage();
        REQUIRE(tile("fine_tune") != nullptr);
    }

    ControlTile& knob() { return *tile("fine_tune"); }
    double value() const { return valueOf("fine_tune"); }

    void type(const juce::String& text)
    {
        knob().startTyping();
        auto& field = test::find<juce::TextEditor>(knob(), knob().getTitle());
        field.setText(text);
        field.keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
        settle();
    }

    void undo()
    {
        app.workspace.undo();
        settle();
    }
};

// Fine is the only setting in it, or none is, as in an app from before Fine.
SoundRules rulesOfApp(bool knowsFine)
{
    if (!knowsFine)
        return {};
    const auto standard = toStore(fine, fine.defaultValue);
    return {.settings = {{.id = std::string{fine.id},
                          .lowest = fine.lowest,
                          .highest = fine.highest,
                          .whole = fine.scale == ControlScale::whole,
                          .choices = {},
                          .startingValue = standard,
                          .whenMissing = standard}}};
}

const ControlValue& storedFine(const Instrument& sound)
{
    REQUIRE(sound.controls.contains("fine_tune"));
    return sound.controls.at("fine_tune");
}
} // namespace

TEST_CASE("Fine stands beside Tune")
{
    FineRig rig;
    const auto tune = rig.tile("tune")->getBounds();
    const auto beside = rig.knob().getBounds();
    CHECK(beside.getY() == tune.getY());
    CHECK(beside.getHeight() == tune.getHeight());
    CHECK(beside.getX() > tune.getRight());
    CHECK(beside.getX() - tune.getRight() < 10);
    CHECK(rig.page->getLocalBounds().contains(rig.page->getLocalArea(rig.knob().getParentComponent(), beside)));
}

TEST_CASE("Fine is dragged and typed in hundredths, a double tap brings 0 back, and each is one undo step")
{
    FineRig rig;
    CHECK(rig.value() == 0);

    Pointer pointer{rig.knob()};
    pointer.press();
    pointer.moveBy(0, -20);
    pointer.moveBy(0, -20);
    pointer.release();
    rig.settle();
    const auto dragged = rig.value();
    CHECK(dragged > 0);
    CHECK(dragged < 100);
    CHECK(dragged == std::round(dragged));

    rig.type("-12");
    CHECK(rig.value() == -12);
    rig.type("+250 ct");
    CHECK(rig.value() == 100);
    rig.type("8");
    CHECK(rig.value() == 8);

    Pointer{rig.knob()}.doubleTap();
    rig.settle();
    CHECK(rig.value() == 0);

    for (const auto before : {8.0, 100.0, -12.0, dragged, 0.0}) {
        rig.undo();
        CHECK(rig.value() == before);
    }
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("Fine is saved with a sound and comes back the same")
{
    for (const auto cents : {-100.0, -1.0, 0.0, 8.0, 100.0}) {
        CAPTURE(cents);
        FineRig rig;
        rig.instrument.set(fine, cents);
        const auto text = soundToText(rig.sound(), rulesOfApp(true));
        REQUIRE(text.ok());
        const auto opened = soundFromText(text.value(), rulesOfApp(true));
        REQUIRE(opened.ok());
        CHECK_FALSE(opened.value().report.keepOriginal());

        FineRig later;
        later.instrument.load(opened.value().sound);
        later.settle();
        CHECK(later.value() == cents);
    }
}

TEST_CASE("a sound saved before Fine opens with 0, and nothing needs repair")
{
    const auto text = soundToText({.name = "Old", .isDrum = false, .controls = {}}, rulesOfApp(false));
    REQUIRE(text.ok());
    REQUIRE(text.value().find("fine_tune") == std::string::npos);
    const auto opened = soundFromText(text.value(), rulesOfApp(true));
    REQUIRE(opened.ok());
    CHECK_FALSE(opened.value().report.keepOriginal());
    CHECK(storedFine(opened.value().sound) == ControlValue(0.0));
}

TEST_CASE("an app from before Fine says that the sound is newer, and keeps the setting")
{
    const auto text = soundToText({.name = "New", .isDrum = false, .controls = {{"fine_tune", 8.0}}}, rulesOfApp(true));
    REQUIRE(text.ok());
    const auto inOldApp = soundFromText(text.value(), rulesOfApp(false));
    REQUIRE(inOldApp.ok());
    CHECK(inOldApp.value().report.newer);
    CHECK(inOldApp.value().report.keepOriginal());

    const auto savedThere = soundToText(inOldApp.value().sound, rulesOfApp(false));
    REQUIRE(savedThere.ok());
    const auto back = soundFromText(savedThere.value(), rulesOfApp(true));
    REQUIRE(back.ok());
    CHECK(storedFine(back.value().sound) == ControlValue(8.0));
}
