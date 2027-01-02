// The large view of a compressor: how it opens and closes, its line, and the sound that runs by.

#include "../HiddenWindow.h"
#include "FaderMouse.h"
#include "MixerRig.h"
#include "core/edit/AutomationCommands.h"
#include "mixer/CompressorPicture.h"
#include "mixer/EqCurve.h"

using namespace iconsequence;
using namespace std::chrono_literals;
using test::FaderMouse;

namespace {
constexpr int height = 171; // Of the picture in the app.
constexpr float unitsPerDecibel = 154.0f / 42;

struct CompressorRig : test::MixerRig {
    CompressorRig() { set(4, Compressor{}); }

    // The place counts from 1, as on screen.
    void set(int place, const Effect& effect)
    {
        REQUIRE(app.workspace.change(setEffect(place - 1, effect)));
        deliverChanges();
    }
    int threshold(int place = 4) const
    {
        const auto& effect = app.editor.song().effects[static_cast<std::size_t>(place - 1)];
        return std::get<Compressor>(effect).threshold.value();
    }

    juce::Button& button(const juce::String& name) { return test::find(*panel, name); }
    void press(const juce::String& name)
    {
        button(name).onClick();
        deliverChanges();
    }
    void open() { press("Edit FX 4"); }

    template <typename Picture>
    Picture* pictureOf()
    {
        for (auto* child : board().getChildren())
            if (auto* found = dynamic_cast<Picture*>(child))
                return found;
        return nullptr;
    }
    mixer::CompressorPicture* picture() { return pictureOf<mixer::CompressorPicture>(); }
    mixer::ThresholdLine& line()
    {
        REQUIRE(picture() != nullptr);
        return picture()->threshold();
    }
    std::optional<int> watchedPlace() { return app.engine.watchedCompressor().place(); }

    // Which effects the shelf has, and to which the tracks can send, counted from 1.
    std::vector<int> cards()
    {
        return placesWhere([this](const auto& name) { return button(name + " on").getParentComponent()->isVisible(); });
    }
    std::vector<int> sends()
    {
        return placesWhere([this](const auto& name) {
            return test::find<mixer::SliderBox>(board(), "Track 7 send to " + name).isVisible();
        });
    }

    static inline const std::vector<int> all{1, 2, 3, 4, 5, 6, 7, 8};

private:
    std::vector<int> placesWhere(const std::function<bool(const juce::String&)>& is)
    {
        std::vector<int> places;
        for (const int place : all)
            if (is("FX " + juce::String(place)))
                places.push_back(place);
        return places;
    }
};

const mixer::EffectSetting& threshold()
{
    return mixer::kindOf(Compressor{})->rows.front().settings.front();
}

juce::Image drawn(juce::Component& component)
{
    return component.createComponentSnapshot(component.getLocalBounds());
}

int countOf(juce::Colour colour, const juce::Image& image, juce::Rectangle<int> area)
{
    int count = 0;
    for (int y = area.getY(); y < area.getBottom(); ++y)
        for (int x = area.getX(); x < area.getRight(); ++x)
            count += test::isNear(image.getPixelAt(x, y), colour) ? 1 : 0;
    return count;
}

int widthOf(const juce::Font& font, const juce::String& text)
{
    return juce::GlyphArrangement::getStringWidthInt(font, text);
}
} // namespace

TEST_CASE("Edit on the hatch and the radar open and close the large view, and all effects stay on the shelf")
{
    CompressorRig rig;
    const auto faderBefore = rig.board().getLocalArea(&rig.fader("Track 7"), rig.fader("Track 7").getLocalBounds());
    for (const char* way : {"Edit FX 4", "Glass of FX 4"}) {
        CAPTURE(way);
        CHECK(rig.picture() == nullptr);
        CHECK(rig.sends() == CompressorRig::all);
        CHECK_FALSE(rig.watchedPlace().has_value());
        rig.press(way);
        REQUIRE(rig.picture() != nullptr);
        CHECK(rig.picture()->getWidth() == rig.board().getWidth());
        CHECK(rig.picture()->getHeight() == height);
        CHECK(rig.sends() == std::vector{4});
        const auto& fader = rig.fader("Track 7");
        CHECK(rig.board().getLocalArea(&fader, fader.getLocalBounds()) == faderBefore);
        CHECK(rig.cards() == CompressorRig::all);
        CHECK(rig.isShown(rig.setting(4, "Ratio", "Compressor")));
        for (const char* button : {"Edit FX 4", "Glass of FX 4"})
            CHECK(rig.button(button).getToggleState());
        CHECK(rig.watchedPlace() == 3);

        rig.press(way);
        for (const char* button : {"Edit FX 4", "Glass of FX 4"})
            CHECK_FALSE(rig.button(button).getToggleState());
    }
    CHECK(rig.picture() == nullptr);
    CHECK_FALSE(rig.watchedPlace().has_value());
}

TEST_CASE("All FX above Master and Escape lead back too")
{
    CompressorRig rig;
    auto& wayBack = test::find<juce::TextButton>(rig.board(), "Back to all effects");
    CHECK_FALSE(wayBack.isVisible());
    rig.open();
    CHECK(wayBack.isVisible());
    CHECK(wayBack.getButtonText() == juce::String::charToString(0x2039) + "  All FX");
    CHECK(wayBack.getHeight() >= 32);
    const auto place = wayBack.getBounds();
    CHECK(rig.board().getLocalBounds().contains(place));
    for (auto* child : rig.board().getChildren())
        if (child != &wayBack && child->isVisible() && child != rig.fader("Master").getParentComponent())
            CHECK_FALSE(child->getBounds().intersects(place));
    const auto& master = rig.fader("Master");
    CHECK(place.getBottom() <= rig.board().getLocalArea(&master, master.getLocalBounds()).getY());

    wayBack.onClick();
    CHECK(rig.picture() == nullptr);
    CHECK_FALSE(wayBack.isVisible());
    rig.open();
    CHECK(rig.panel->goBack());
    CHECK(rig.picture() == nullptr);
    CHECK_FALSE(rig.panel->goBack()); // The next Escape closes the mixer.
}

TEST_CASE("from one large view, Edit of another effect goes straight there")
{
    CompressorRig rig;
    rig.set(5, Compressor{.threshold = CompressorThreshold{-20}});
    rig.set(6, Eq{});
    rig.open();
    CHECK(rig.line().amount() == -9);
    rig.press("Glass of FX 5");
    CHECK(rig.line().amount() == -20);
    CHECK(rig.sends() == std::vector{5});
    CHECK(rig.watchedPlace() == 4);
    CHECK_FALSE(rig.button("Edit FX 4").getToggleState());
    CHECK(rig.button("Edit FX 5").getToggleState());
    FaderMouse{rig.line()}.turnWheel(1);
    CHECK(rig.threshold(5) == -19);
    CHECK(rig.threshold(4) == -9);

    rig.press("Edit FX 6");
    CHECK(rig.picture() == nullptr);
    CHECK(rig.pictureOf<mixer::EqCurve>() != nullptr);
    CHECK(rig.cards() == CompressorRig::all);
    CHECK_FALSE(rig.watchedPlace().has_value());
    test::find<juce::Button>(rig.board(), "Back to all effects").onClick();
    CHECK(rig.pictureOf<mixer::EqCurve>() == nullptr);
    CHECK(rig.cards() == CompressorRig::all);
    CHECK(rig.sends() == CompressorRig::all);

    rig.open();
    CHECK(rig.line().amount() == -9);
    CHECK(rig.cards() == CompressorRig::all);
}

TEST_CASE("the large view of a compressor closes when that one goes away")
{
    CompressorRig rig;
    rig.open();
    SUBCASE("with its cross")
    {
        rig.press("Remove FX 4");
    }
    SUBCASE("with Undo")
    {
        rig.app.workspace.undo();
    }
    SUBCASE("for another effect")
    {
        rig.set(4, Delay{});
    }
    SUBCASE("in another song, which has one in the same place")
    {
        Song other = makeNewSong();
        other.effects[3] = Compressor{};
        REQUIRE(rig.app.workspace.openSong(other).ok());
    }
    SUBCASE("while its line is held")
    {
        FaderMouse hand{rig.line()};
        hand.press(rig.line().lineAt());
        hand.moveTo(120);
        REQUIRE(rig.threshold() < -9);
        rig.set(4, NoEffect{});
        const auto before = rig.app.editor.song();
        hand.moveTo(60);
        hand.release();
        CHECK(rig.app.editor.song() == before);
        CHECK_FALSE(rig.app.workspace.isGridHeld());
    }
    rig.deliverChanges();
    CHECK(rig.picture() == nullptr);
    CHECK(rig.sends() == CompressorRig::all);
    CHECK_FALSE(rig.watchedPlace().has_value());
}

TEST_CASE("a view that another finger closes lets go of its line")
{
    CompressorRig rig;
    rig.open();
    auto& line = rig.line();
    FaderMouse hand{line};
    hand.press(line.lineAt());
    hand.moveTo(120);
    const int dragged = rig.threshold();
    REQUIRE(dragged < -9);
    rig.press("Edit FX 4");
    CHECK(rig.picture() == nullptr);
    hand.moveTo(20);
    hand.release();
    CHECK(rig.threshold() == dragged);
    CHECK_FALSE(rig.app.workspace.isGridHeld());
    rig.app.workspace.undo();
    CHECK(rig.threshold() == -9);
}

TEST_CASE("the shelf still slides below the large view, and the name of the effect leads back to it")
{
    CompressorRig rig;
    for (const int place : {2, 3})
        rig.set(place, Compressor{});
    rig.open();
    auto& shelf = *rig.button("Edit FX 4").findParentComponentOfClass<mixer::EffectShelf>();
    REQUIRE(shelf.canSlide());
    for (const int place : CompressorRig::all) {
        CAPTURE(place);
        CHECK(rig.inColumn("FX " + juce::String(place)).isVisible() == (place == 4));
    }
    const auto rowOf = [&rig](const juce::Component& part) {
        return rig.board().getLocalArea(&part, part.getLocalBounds()).getVerticalRange();
    };
    auto& name = rig.inColumn("FX 4");
    CHECK(rowOf(name).getStart() > rig.picture()->getBottom());
    CHECK(rowOf(name) == rowOf(rig.send(1, 4)));

    shelf.slideTo(0);
    REQUIRE(shelf.position() == 0);
    name.onClick();
    test::letTimeGoBy(400);
    CHECK(shelf.position() > 0);
}

TEST_CASE("the line of the threshold goes exactly with the hand, and one drag is one step to undo")
{
    CompressorRig rig;
    rig.open();
    auto& line = rig.line();
    CHECK(line.getHeight() == 154);
    const float before = line.lineAt();
    CHECK(before == doctest::Approx(15 * unitsPerDecibel));
    constexpr float slip = 5; // The first part of a movement can still be a tap.
    FaderMouse hand{line};
    hand.press(before + 6); // Not right on it.
    CHECK(rig.threshold() == -9);
    hand.moveTo(before + 6 + 3);
    CHECK(rig.threshold() == -9);
    hand.moveTo(before + 6 + slip + 5 * unitsPerDecibel);
    CHECK(rig.threshold() == -14);
    hand.moveTo(before + 6 + slip + 10 * unitsPerDecibel);
    hand.release();
    CHECK(rig.threshold() == -19);
    CHECK(line.lineAt() == doctest::Approx(before + 10 * unitsPerDecibel));
    rig.deliverChanges();
    CHECK(rig.setting(4, "Threshold", "Compressor").amount() == -19);

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.threshold() == -9);
    CHECK(line.lineAt() == doctest::Approx(before));

    for (const auto& [place, end] : {std::pair{4000.0f, -36}, {-4000.0f, 0}}) {
        hand.press(line.lineAt());
        hand.moveTo(place);
        hand.release();
        CHECK(rig.threshold() == end);
        CHECK(line.getLocalBounds().contains(line.labelArea()));
    }
    hand.doubleClick();
    CHECK(rig.threshold() == -9);
}

TEST_CASE("Escape brings the threshold back while the line is held")
{
    CompressorRig rig;
    rig.open();
    test::HiddenWindow window{rig.board()};
    FaderMouse hand{rig.line()};
    hand.press(rig.line().lineAt());
    hand.moveTo(120);
    REQUIRE(rig.threshold() < -9);
    CHECK(window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey}));
    CHECK(rig.threshold() == -9);
    hand.releaseAt(20);
    CHECK(rig.threshold() == -9);
    CHECK(rig.picture() != nullptr);
}

TEST_CASE("one notch of the wheel is 1 dB wherever the pointer stands, and only a press near the line takes hold of it")
{
    CompressorRig rig;
    rig.open();
    auto& picture = *rig.picture();
    auto& line = rig.line();
    const int y = juce::roundToInt(line.lineAt());
    for (const auto& place : {juce::Point{600, y}, {600, y - 20}, {600, y + 20}, {60, y + 8}})
        CHECK(picture.getComponentAt(place) == &line);
    for (const auto& place : {juce::Point{600, y + 26}, {600, 150}, {20, y}, {600, 165}, {1220, y}})
        CHECK(picture.getComponentAt(place) == &picture);

    test::HiddenWindow window{rig.board()};
    const auto turnAt = [&](juce::Point<float> place, float up) {
        static juce::int64 now = 1000;
        window.turnWheelAt(picture, place, {0.0f, up, false, false, false}, now += 1000);
    };
    auto& autoGain = test::find<mixer::RackButton>(picture, "Auto Gain");
    turnAt(autoGain.getBounds().getCentre().toFloat(), FaderMouse::oneNotch);
    CHECK(rig.threshold() == -9);
    int expected = -9;
    for (const auto& place : {juce::Point{600.0f, 60.0f}, {600.0f, 150.0f}, {1220.0f, 100.0f}, {10.0f, 100.0f}}) {
        turnAt(place, FaderMouse::oneNotch);
        CHECK(rig.threshold() == ++expected);
    }
    turnAt({600, 150}, -FaderMouse::oneNotch);
    CHECK(rig.threshold() == --expected);
}

TEST_CASE("Mix and Sidechain stand beside the sound, change the song like the pedal, and one drag is one step to undo")
{
    CompressorRig rig;
    rig.open();
    const auto compressor = [&] { return std::get<Compressor>(rig.app.editor.song().effects[3]); };
    for (const char* name : {"Mix", "Sidechain"}) {
        CAPTURE(name);
        const Compressor before{.mix = CompressorMix{40}, .sidechain = CompressorSidechain{3}};
        rig.set(4, before);
        auto& box = test::find<mixer::SliderBox>(*rig.picture(), name);
        auto& row = dynamic_cast<mixer::EffectBar&>(rig.panel->rowOverControls()).mixBox();
        const bool isMix = juce::String{name} == "Mix";
        const auto onShelf = [&] { return isMix ? row.mix() : rig.setting(4, name, "Compressor").amount(); };
        CHECK(rig.picture()->getLocalBounds().contains(box.getBounds()));
        CHECK_FALSE(box.getBounds().intersects(rig.picture()->plot()));
        CHECK_FALSE(box.getBounds().intersects(rig.picture()->bar()));
        CHECK(box.amount() == onShelf());

        FaderMouse{box}.drag(-300);
        rig.deliverChanges();
        Compressor expected = before;
        if (juce::String{name} == "Mix")
            expected.mix = CompressorMix{100};
        else
            expected.sidechain = CompressorSidechain{16};
        CHECK(compressor() == expected);
        CHECK(onShelf() == box.amount());
        rig.app.workspace.undo();
        rig.deliverChanges();
        CHECK(compressor() == before);

        if (isMix)
            row.numberBox().setText("39", juce::sendNotificationSync);
        else
            FaderMouse{rig.setting(4, name, "Compressor")}.turnWheel(-1);
        rig.deliverChanges();
        CHECK(box.amount() == onShelf());
        CHECK(compressor() != before);
    }
}

TEST_CASE("Bass cut, Gain and Auto Gain stand beside the sound, sync with the pedal, and undo in one step")
{
    CompressorRig rig;
    rig.open();
    const auto compressor = [&] { return std::get<Compressor>(rig.app.editor.song().effects[3]); };
    auto& bassCut = test::find<mixer::SliderBox>(*rig.picture(), "Bass cut");
    auto& gain = test::find<mixer::SliderBox>(*rig.picture(), "Gain");
    auto& autoGain = test::find<mixer::RackButton>(*rig.picture(), "Auto Gain");
    auto& pedalBassCut = rig.setting(4, "Bass cut", "Compressor");
    auto& pedalGain = rig.setting(4, "Gain", "Compressor");
    auto& pedalAutoGain = rig.button("FX 4 Compressor Auto Gain");

    for (const juce::Component* control : std::initializer_list<const juce::Component*>{&bassCut, &gain, &autoGain}) {
        CHECK(rig.picture()->getLocalBounds().contains(control->getBounds()));
        CHECK_FALSE(control->getBounds().intersects(rig.picture()->plot()));
        CHECK_FALSE(control->getBounds().intersects(rig.picture()->bar()));
    }
    CHECK(gain.getRight() < autoGain.getX());
    CHECK(gain.getY() == autoGain.getY());
    CHECK(gain.getHeight() == autoGain.getHeight());
    CHECK(bassCut.getBottom() < gain.getY());
    CHECK_FALSE(bassCut.getBounds().intersects(gain.getBounds()));

    // Bass cut drags from Off to 500 Hz, syncs with the pedal, and undoes in one step.
    CHECK(bassCut.amount() == 0);
    FaderMouse{bassCut}.drag(-300);
    rig.deliverChanges();
    CHECK(compressor().bassCut == std::optional{CompressorBassCut{500}});
    CHECK(pedalBassCut.amount() == bassCut.amount());
    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK_FALSE(compressor().bassCut.has_value());
    CHECK(bassCut.amount() == 0);

    // Auto Gain toggles beside Gain, syncs with the pedal, keeps manual Gain active as trim, and undoes.
    CHECK_FALSE(autoGain.getToggleState());
    autoGain.onClick();
    rig.deliverChanges();
    CHECK(compressor().autoGain);
    CHECK(autoGain.getToggleState());
    CHECK(pedalAutoGain.getToggleState());
    CHECK(gain.isEnabled());
    FaderMouse{gain}.turnWheel(2);
    rig.deliverChanges();
    CHECK(compressor().gain == CompressorGain{2});
    CHECK(pedalGain.amount() == 2);
    CHECK(compressor().autoGain);
    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(compressor().gain == CompressorGain{0});
    CHECK(compressor().autoGain);
    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK_FALSE(compressor().autoGain);
    CHECK_FALSE(autoGain.getToggleState());
    CHECK_FALSE(pedalAutoGain.getToggleState());
}

TEST_CASE("the line goes into an armed automation note, and its name gets the purple edge")
{
    CompressorRig rig;
    constexpr SlotPosition place{5, 0};
    rig.app.workspace.showSide(PatternSide::automation);
    rig.app.workspace.putAutomationNote(place);
    rig.app.workspace.setArmed(true);
    rig.deliverChanges();
    rig.open();
    const auto hasPurpleEdge = [&] {
        auto& line = rig.line();
        const auto edge = line.labelArea().expanded(2);
        return test::isNear(drawn(line).getPixelAt(edge.getRight() - 1, edge.getCentreY()), look::colour::automation);
    };
    CHECK_FALSE(hasPurpleEdge());
    FaderMouse{rig.line()}.turnWheel(-3);
    rig.deliverChanges();
    const auto changes = rig.app.workspace.shownAutomation().at(place).changes;
    CHECK(changes == ControlChanges{{"effect.4.compressor.threshold", -12.0}});
    CHECK(rig.threshold() == -9);
    CHECK(rig.line().amount() == -12);
    CHECK(rig.line().isInNote());
    CHECK(hasPurpleEdge());

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.line().amount() == -9);
    CHECK_FALSE(hasPurpleEdge());
}

TEST_CASE("while a song plays, the line stands where automation has the threshold")
{
    CompressorRig rig;
    const AutomationNote note{.changes = {{"effect.4.compressor.threshold", -24.0}}};
    REQUIRE(rig.app.workspace.change(setAutomationNote(rig.app.workspace.shownPlace(), {0, 2}, note)));
    rig.deliverChanges();
    rig.open();
    rig.app.workspace.togglePlay();
    const auto playSteps = [&](double steps) {
        constexpr int framesPerRefresh = 800;
        for (int frames = 0; frames < steps * test::Rig::framesPerStep; frames += framesPerRefresh)
            rig.run(framesPerRefresh);
        rig.deliverChanges();
    };
    playSteps(1.5);
    CHECK(rig.line().amount() == -9);
    playSteps(1.5);
    CHECK(rig.line().amount() == -24);
    CHECK_FALSE(rig.line().isInNote());
    CHECK(rig.threshold() == -9);
}

TEST_CASE("what a compressor leaves is grey, what it takes away stands over that in orange, and the bar shows both")
{
    mixer::SquashHistory history;
    mixer::CompressorPicture picture{history};
    picture.setSize(1248, height);
    const auto plot = picture.plot();
    const auto isAt = [&](const juce::Image& image, float decibels, juce::Colour colour) {
        const int y = plot.getY() + juce::roundToInt((6 - decibels) * unitsPerDecibel);
        return test::isNear(image.getPixelAt(plot.getCentreX(), y), colour);
    };
    const auto ground = look::fixed::meterGround;
    CHECK(isAt(drawn(picture), -30, ground));

    const mixer::SquashHistory::Clock::time_point beginning{};
    // The Gain has made it as loud as before, and the picture shows the squashing all the same.
    history.update(std::vector<CompressedPiece>(900, {.before = 1, .squashed = 12, .after = 1}), beginning, 0);
    auto image = drawn(picture);
    CHECK(isAt(image, 3, ground));
    CHECK(isAt(image, -4, look::fixed::squashed));
    CHECK(isAt(image, -11, look::fixed::squashed));
    CHECK(isAt(image, -14, look::fixed::soundLeft));
    CHECK(isAt(image, -34, look::fixed::soundLeft));

    const auto bar = picture.bar();
    const auto isBarAt = [&](double decibels) {
        const auto y = bar.getY() + juce::roundToInt(bar.getHeight() * decibels / 24);
        return test::isNear(image.getPixelAt(bar.getCentreX(), y), look::fixed::squashed);
    };
    CHECK(isBarAt(11));
    CHECK_FALSE(isBarAt(13));
    // The compressor lets go. Then the bar is shorter, and the line stays at the most of the last second.
    history.update(std::vector<CompressedPiece>(100, {.before = 0.5f, .squashed = 4, .after = 0.25f}),
                   beginning + 500ms, 0);
    image = drawn(picture);
    CHECK(isBarAt(3));
    CHECK_FALSE(isBarAt(8));
    CHECK(isBarAt(11.9)); // In the middle of the line.
    CHECK(picture.createAccessibilityHandler()->getDescription() ==
          "Threshold " + threshold().text(-9) + ", squashed by up to 12 dB in the last second");
}

TEST_CASE("the words of the picture of a compressor have room beside each other")
{
    mixer::SquashHistory history;
    mixer::CompressorPicture picture{history};
    picture.setSize(1248, height);
    const auto label = look::font::label(), number = look::font::heading();
    CHECK(mixer::loudestInWords(std::nullopt, 0).isEmpty());
    const auto minus = juce::String::charToString(0x2212);
    const mixer::SquashHistory::Loudest some{-1.14f, 0.96f};
    CHECK(mixer::loudestInWords(some, 0) == "Loudest before " + minus + "1.1 dB, after +1.0 dB");
    CHECK(mixer::loudestInWords(some, 1) == "Loudest in Track 1 " + minus + "1.1 dB, out +1.0 dB");
    CHECK(mixer::loudestInWords(some, 0, true) == "Loudest detector " + minus + "1.1 dB, out +1.0 dB");
    const int threeSecondsAgo = picture.plot().getRight() - picture.plot().getWidth() * 3 / 4;
    for (const int track : {0, trackCount}) {
        const auto widest = mixer::loudestInWords(mixer::SquashHistory::Loudest{-35.9f, -35.9f}, track);
        CHECK(picture.plot().getX() + widthOf(label, widest) + 12 <= threeSecondsAgo - widthOf(label, "3 s ago") / 2);
    }
    const auto& sidechain = test::find<mixer::SliderBox>(picture, "Sidechain");
    const auto& bassCut = test::find<mixer::SliderBox>(picture, "Bass cut");
    const auto& gain = test::find<mixer::SliderBox>(picture, "Gain");
    const auto& autoGain = test::find<mixer::RackButton>(picture, "Auto Gain");
    CHECK(widthOf(label, "Squashed") + 4 <= picture.getWidth() - sidechain.getRight());
    CHECK(widthOf(number, minus + "36.0 dB") <= picture.getWidth() - sidechain.getRight());
    CHECK(widthOf(label, "Sidechain") + 6 + widthOf(number, "Track 16") <= sidechain.getWidth() - 12);
    CHECK(widthOf(label, "Bass cut") + 6 + widthOf(number, "500 Hz") <= bassCut.getWidth() - 12);
    CHECK(widthOf(label, "Gain") + 6 + widthOf(number, minus + "18.0 dB") <= gain.getWidth() - 12);
    CHECK(widthOf(label, autoGain.getButtonText()) + 8 <= autoGain.getWidth());
    const int insideLabel = picture.threshold().labelArea().getWidth() - 16;
    CHECK(widthOf(label, "Threshold") + 6 + widthOf(number, threshold().text(-36)) <= insideLabel);
}

TEST_CASE("the sound runs by while the song plays, and only while the large view is open")
{
    CompressorRig rig;
    rig.set(4, Compressor{.threshold = CompressorThreshold{-36}});
    for (int step = 0; step < stepCount; ++step)
        rig.put(0, step, test::noteWith(60));
    REQUIRE(rig.app.workspace.change(setSend(0, 3, Volume{100})));
    rig.deliverChanges();
    const auto letItPlay = [&](int times) {
        for (int time = 0; time < times; ++time) {
            rig.run(4800);
            test::letTimeGoBy(100);
        }
    };
    const auto squashed = [&] { return countOf(look::fixed::squashed, drawn(*rig.picture()), rig.picture()->plot()); };
    auto& watched = rig.app.engine.watchedCompressor();
    rig.app.workspace.togglePlay();
    letItPlay(1);
    CHECK(watched.takeNew().empty());
    rig.open();
    CHECK(squashed() == 0);
    CHECK(rig.playUntil([&] { return squashed() > 100; }));

    SUBCASE("the way back ends it, and the next time the picture begins empty")
    {
        rig.open(); // The same button.
        REQUIRE(rig.picture() == nullptr);
        letItPlay(2);
        CHECK(watched.takeNew().empty());
        rig.open();
        CHECK(squashed() == 0);
    }
    SUBCASE("another compressor begins empty, too")
    {
        rig.set(5, Compressor{});
        rig.press("Edit FX 5");
        CHECK(squashed() == 0);
    }
    SUBCASE("another Sidechain begins empty, too, because that is another sound")
    {
        rig.set(4, Compressor{.threshold = CompressorThreshold{-36}, .sidechain = CompressorSidechain{9}});
        CHECK(squashed() == 0);
    }
    SUBCASE("so does a Mixer that closes")
    {
        rig.panel.reset();
        CHECK_FALSE(rig.watchedPlace().has_value());
    }
}

TEST_CASE("the large view waveform shows the post-Bass-cut detector signal so the Threshold line matches what triggers")
{
    CompressorRig rig;
    // Pure low sine (~65 Hz, C2) triggers heavily with Bass cut Off, and drops below threshold with Bass cut at 500 Hz.
    Song song = rig.app.editor.song();
    song.instruments[0].controls["waveform"] = std::string{"sine"};
    song.effects[3] = Compressor{.threshold = CompressorThreshold{-20}, .ratio = CompressorRatio{16}};
    for (int step = 0; step < stepCount; ++step)
        slotIn(song, 0, {0, step}) = test::noteWith(36);
    song.tracks[0].sends[3] = Volume{100};
    REQUIRE(rig.app.workspace.openSong(song).ok());
    rig.deliverChanges();

    const auto squashed = [&] { return countOf(look::fixed::squashed, drawn(*rig.picture()), rig.picture()->plot()); };
    const auto letItPlay = [&] {
        for (int round = 0; round < 8; ++round) {
            rig.run(4800);
            test::letTimeGoBy(100);
        }
    };
    rig.app.workspace.togglePlay();
    rig.open();
    letItPlay();
    const int squashedOff = squashed();
    CHECK(squashedOff > 500);

    // Turn Bass cut to 500 Hz and re-open so only the post-Bass-cut detector waveform fills the plot.
    rig.set(4, Compressor{
                   .threshold = CompressorThreshold{-20}, .ratio = CompressorRatio{16}, .bassCut = CompressorBassCut{500}});
    rig.open();
    rig.open();
    letItPlay();
    CHECK(squashed() < squashedOff / 10);
}

TEST_CASE("after a press on the line or beside it, the arrow keys move the threshold, and nothing else")
{
    for (const bool isOnLine : {true, false}) {
        CAPTURE(isOnLine);
        CompressorRig rig;
        rig.open();
        test::HiddenWindow window{rig.board()};
        auto expected = rig.app.editor.song();
        const int before = rig.threshold();
        const juce::Component& pressed = isOnLine ? static_cast<juce::Component&>(rig.line()) : *rig.picture();
        const auto place =
            isOnLine ? juce::Point{300.0f, rig.line().lineAt()} : rig.picture()->bar().getCentre().toFloat();
        window.clickAt(pressed, place, 1000);
        for (const int key : {juce::KeyPress::upKey, juce::KeyPress::upKey, juce::KeyPress::downKey})
            CHECK(window.getPeer()->handleKeyPress(juce::KeyPress{key}));
        rig.deliverChanges();
        CHECK(rig.threshold() == before + 1);
        std::get<Compressor>(expected.effects[3]).threshold = CompressorThreshold{before + 1};
        CHECK(rig.app.editor.song() == expected);
    }
}

TEST_CASE("the keyboard comes back to Edit when All FX closes the large view")
{
    CompressorRig rig;
    juce::Component page;
    page.setSize(1248, 600);
    page.addAndMakeVisible(rig.board());
    page.addAndMakeVisible(*rig.panel);
    rig.panel->setTopLeftPosition(0, 400);
    const test::HiddenWindow window{page};
    rig.open();
    CHECK_FALSE(rig.button("Glass of FX 4").getWantsKeyboardFocus()); // It would be the same thing twice.
    auto& wayBack = test::find<juce::Button>(rig.board(), "Back to all effects");
    wayBack.grabKeyboardFocus();
    REQUIRE(wayBack.hasKeyboardFocus(false));
    wayBack.onClick();
    CHECK(rig.button("Edit FX 4").hasKeyboardFocus(false));
}
